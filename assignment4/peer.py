import re
import sys
import math
import struct
import socket
import threading
from pathlib import Path
from typing import Iterable

import message
import network

# timeout in seconds for socket operations
SOCKET_TIMEOUT = 1
# interval in seconds of how often to advertise files automatically
ADVERTISE_INTERVAL = 180
# Default port to start peer on
PEER_PORT = 6000

# Constants from message and network modules
IP_SIZE = message.IP_SIZE
DATA_SIZE = message.DATA_SIZE
CHECKSUM = message.CHECKSUM

NETWORK_ADDRESS = network.ADDRESS
NETWORK_PORT = network.PORT


class Peer:
    def __init__(self, ip: str, port: int) -> None:
        self.running = False

        # Resolve IP address and set peer ID
        # Converts to ip string for consistency (e.g., 'localhost' -> '127.0.0.1')
        ip = socket.gethostbyname(ip)
        self.id = (ip, port)

        self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.socket.settimeout(SOCKET_TIMEOUT)
        self.socket.bind(self.id)
        self.socket.listen()

        # Set up peer directory and load available files
        self.directory = ip + "-" + str(self.id[1]) + "/"
        directory_path = Path(self.directory)
        directory_path.mkdir(parents=True, exist_ok=True)
        self.files = {
            entry.name for entry in directory_path.iterdir() if entry.is_file()
        }

        self.peers = set()
        self.peer_lock = threading.Lock()

    def __del__(self) -> None:
        # Close the peer socket on deletion
        try:
            self.socket.close()
        except Exception as error:
            print(f"Error closing peer socket: {error}")

    def start(self) -> None:
        """
        Start the peer operations including registration, advertising, and
        receiving messages. Also provides a simple CLI for user interactions.
        """
        self.running = True
        self.register_peer()
        threading.Thread(target=self.advertise, daemon=True).start()
        threading.Thread(target=self.receive_messages, daemon=True).start()

        # This is a rudimentary CLI loop for user interaction.
        while self.running:
            try:
                print(f"1. Lookup files\n" f"2. Request file\n" f"3. Exit\n")
                choice = input(f"Enter your choice: ")
                match choice:
                    case "1":
                        self.lookup_files()
                    case "2":
                        self.request_file()
                    case "3":
                        self.running = False
                    case "":
                        continue
                    case _:
                        print("Invalid choice. Please try again.")
            except KeyboardInterrupt:
                self.running = False
            except Exception as error:
                print(f"Error in main loop: {error}")
                continue

    def register_peer(self) -> None:
        """
        Register the peer with the central network to obtain the list of
        known peers.
        """
        # Connect to the central network
        soc = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            soc.settimeout(SOCKET_TIMEOUT)
            soc.connect((NETWORK_ADDRESS, NETWORK_PORT))
            print(f"Connected to network at {NETWORK_ADDRESS}:{NETWORK_PORT}")
        except Exception as error:
            print(f"Error connecting to network: {error}")
            self.running = False
            soc.close()
            return

        # Get the list of known peers from the network
        for peer in self.get_peers(soc):
            with self.peer_lock:
                self.peers.add(peer)

        print(f"Total peers registered: {len(self.peers)}")
        soc.close()

    def get_peers(self, soc: socket.socket) -> Iterable[tuple[str, int]]:
        """
        Get the list of known peers from the central network.
        """
        ip, port = self.id
        ip_string = socket.gethostbyname(ip)
        network_message = message.NetworkMessage((ip_string, port))

        soc.send(network_message.bytes)
        data = soc.recv(DATA_SIZE)
        type_size = struct.calcsize(f"!c")
        message_type = struct.unpack("!c", data[:type_size])[0].decode()

        # This should never happen
        if message_type != "P":
            print("Invalid peer message from network")
            return []

        peer_message = message.PeerMessage.from_bytes(data)
        return peer_message.peers

    def advertise(self) -> None:
        """
        Periodically advertise the peer's available files to all known peers.
        Updates the file list in case of changes before each advertisement.
        """
        while True:
            # Update the file list in case of manual changes
            directory_path = Path(self.directory)
            self.files = {
                entry.name for entry in directory_path.iterdir() if entry.is_file()
            }
            self.offer_files()

            threading.Event().wait(ADVERTISE_INTERVAL)

    def offer_files(self) -> None:
        """
        Offer the peer's available files to all known peers.
        """
        with self.peer_lock:
            dead_peers = set()
            for peer in self.peers:
                if peer == self.id:
                    continue

                soc = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                try:
                    soc.connect(peer)
                    offer_message = message.OfferMessage(self.id, self.files)
                    soc.send(offer_message.bytes)
                except ConnectionRefusedError:
                    dead_peers.add(peer)
                finally:
                    soc.close()

            # Remove dead peers from the known peer list
            for dead_peer in dead_peers:
                self.peers.remove(dead_peer)
                print(f"Removed dead peer: {dead_peer}")

    def lookup_files(self) -> None:
        """
        Lookup files from known peers. Allows the user to select a peer
        and sends a lookup message to that peer.
        """
        # Convert to list for indexing choice
        peer_list = list(self.peers)

        print(f"Known peers ({len(peer_list)}):")
        for idx, peer in enumerate(peer_list):
            if peer == self.id:
                print(f"{idx}. {peer} (self)")
            else:
                print(f"{idx}. {peer}")

        choice = input("Choose a peer to lookup files (press Enter to continue): ")

        if not choice:
            return

        if not choice.isdigit():
            print("Invalid choice.")
            return

        # If choice is self, display local files else send lookup message
        choice = int(choice)
        if 0 <= choice < len(peer_list):
            peer_id = peer_list[choice]
            if peer_id == self.id:
                print("Local files:")
                for file in self.files:
                    print(f"  {file}")
                return

            soc = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            try:
                soc.connect(peer_id)
                lookup_message = message.LookupMessage(self.id)
                soc.send(lookup_message.bytes)
            except Exception as error:
                print(f"Error looking up files of {peer_id}: {error}")
            finally:
                soc.close()

    def request_file(self) -> None:
        """
        Request a file from a selected peer. Allows the user to choose a peer
        and specify the file name to request. Handles the file transfer process.
        """
        # Convert to list for indexing choice
        peer_list = list(self.peers)

        print(f"Known peers ({len(peer_list)}):")
        for idx, peer in enumerate(peer_list):
            if peer == self.id:
                print(f"{idx}. {peer} (self)")
            else:
                print(f"{idx}. {peer}")

        choice = input(
            "Choose a peer to request a file from (press Enter to continue): "
        )

        if not choice:
            return

        if not choice.isdigit():
            print("Invalid choice.")
            return

        # If choice is self, reject else proceed to request file
        choice = int(choice)
        if 0 <= choice < len(peer_list):
            peer_id = peer_list[choice]
            if peer_id == self.id:
                print("Cannot request file from self.")
                return

            file_name = input("Enter the file name to request: ")
            if file_name in self.files:
                print(f"File {file_name} already exists in local files.")
                return

            # Handle file request and first chunk reception
            # If timeout occurs, assume file not available (peer busy/missing or file not found)
            soc = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            try:
                soc.connect(peer_id)
                request_message = message.RequestMessage(self.id, file_name)
                soc.send(request_message.bytes)
                self.handle_transfer(soc, file_name)
            except Exception as error:
                print(f"Error requesting file from {peer_id}: {error}")
            finally:
                soc.close()

    def receive_messages(self) -> None:
        """
        Continuously listen for incoming messages from other peers and
        dispatch them to handler thread.
        """
        while True:
            try:
                soc, addr = self.socket.accept()
                threading.Thread(
                    target=self.handle_response, args=(soc, addr), daemon=True
                ).start()
            except TimeoutError:
                pass
            except KeyboardInterrupt:
                print("Peer shutting down...")
                self.running = False
            except Exception as error:
                print(f"Error receiving message: {error}")

    def handle_response(self, soc: socket.socket, addr: tuple[str, int]) -> None:
        """
        Handle incoming messages from other peers based on message type.
        """
        data = soc.recv(DATA_SIZE)

        type_size = struct.calcsize("!c")
        message_type = struct.unpack("!c", data[:type_size])[0].decode()

        try:
            match message_type:
                case "O":
                    self.handle_offer(data)
                case "R":
                    self.handle_request(data, soc)
                case "L":
                    self.handle_lookup(data)
                case _:
                    print(f"Unknown message type: {message_type} from {addr}")
        finally:
            soc.close()

    def handle_offer(self, data: bytes) -> None:
        """
        Handle incoming offer messages from other peers. Updates the peer list
        if a new peer is discovered and displays the offered files.
        """
        try:
            offer_message = message.OfferMessage.from_bytes(data)

            if offer_message.id not in self.peers:
                with self.peer_lock:
                    self.peers.add(offer_message.id)

            print(f"\nReceived offer message from {offer_message.id}:")
            for file in offer_message.files:
                print(f"  {file}")
        except Exception as error:
            print(f"Error handling offer message: {error}")

    def handle_request(self, data: bytes, soc: socket.socket) -> None:
        """
        Handle incoming request messages from other peers. Sends the requested
        file in chunks and manages acknowledgments.
        """
        try:
            request_message = message.RequestMessage.from_bytes(data)

            print(f"\nReceived request message from {request_message.id}:")
            print(f"  {request_message.file_name}")
            if request_message.file_name in self.files:
                with open(self.directory + request_message.file_name, "rb") as file:
                    file_data = file.read()
                    total_chunks = math.ceil(len(file_data) / DATA_SIZE)

                    # Send file in chunks with acknowledgment handling
                    chunk_num = 0
                    while True:
                        start = chunk_num * DATA_SIZE
                        end = start + DATA_SIZE
                        chunk_data = file_data[start:end]
                        checksum = sum(chunk_data) % CHECKSUM
                        transfer_message = message.TransferMessage(
                            total_chunks, chunk_num, checksum, chunk_data
                        )
                        try:
                            soc.send(transfer_message.bytes)
                            ack_data = soc.recv(struct.calcsize("!cI"))

                            ack_message = message.AcknowledgmentMessage.from_bytes(
                                ack_data
                            )

                            if ack_message.ack_num == chunk_num + 1:
                                chunk_num += 1

                            if ack_message.ack_num >= total_chunks:
                                print(
                                    f"File {request_message.file_name} sent successfully."
                                )
                                break
                        # If timeout occurs, resend the chunk
                        except TimeoutError:
                            continue
                        except Exception as error:
                            print(f"Error sending chunk {chunk_num}: {error}")
                            break

        except Exception as error:
            print(f"Error handling request message: {error}")

    def handle_lookup(self, data: bytes) -> None:
        """
        Handle incoming lookup messages from other peers. Sends an offer
        message back to the requesting peer.
        """
        soc = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            lookup_message = message.LookupMessage.from_bytes(data)

            print(f"\nReceived lookup message from {lookup_message.id}")
            offer_message = message.OfferMessage(self.id, self.files)
            soc.connect(lookup_message.id)
            soc.send(offer_message.bytes)
        except Exception as error:
            print(f"Error handling lookup message: {error}")
        finally:
            soc.close()

    def handle_transfer(self, soc: socket.socket, file_name: str) -> None:
        """
        Handle incoming file transfer messages from other peers.
        """
        # Receive first chunk
        try:
            message_size = struct.calcsize(
                f"!c" + "III" + f"{DATA_SIZE}s",
            )
            data = soc.recv(message_size)

            # If no data received, assume transfer failed (socket closed by sender due to not found/busy)
            if not data:
                return

            transfer_message = message.TransferMessage.from_bytes(data)

            if transfer_message.chunk_num != 0:
                print(f"Invalid first chunk received for file {file_name}.")
                soc.close()
                return

            # Validate checksum of first chunk (more to follow)
            checksum = sum(transfer_message.data) % CHECKSUM
            if checksum != transfer_message.checksum:
                print(f"Checksum mismatch for first chunk of file {file_name}.")
                soc.close()
                return

            # Write first chunk to file and send acknowledgment for next chunk
            with open(self.directory + file_name, "wb") as file:
                file.write(transfer_message.data)
                acknowledgement_message = message.AcknowledgmentMessage(1)
                soc.send(acknowledgement_message.bytes)

            if transfer_message.total_chunks == 1:
                print(f"File {file_name} received successfully.")
                self.files.add(file_name)
                soc.close()
                return
        except TimeoutError:
            return
        except Exception as error:
            print(f"Error requesting file {file_name}: {error}")
            soc.close()
            return

        # Receive remaining chunks
        try:
            current_chunk = 1
            with open(self.directory + file_name, "ab") as file:
                while True:
                    transfer_message = message.TransferMessage.from_bytes(
                        soc.recv(message_size)
                    )

                    if transfer_message.chunk_num != current_chunk:
                        continue

                    # Validate checksum
                    checksum = sum(transfer_message.data) % CHECKSUM
                    if checksum != transfer_message.checksum:
                        continue

                    current_chunk += 1
                    file.write(transfer_message.data)
                    acknowledgement_message = message.AcknowledgmentMessage(
                        current_chunk
                    )
                    soc.send(acknowledgement_message.bytes)

                    if current_chunk >= transfer_message.total_chunks:
                        print(f"File {file_name} received successfully.")
                        break
                file.flush()
                self.files.add(file_name)
        except TimeoutError:
            return
        except Exception as error:
            print(f"Error requesting file {file_name}: {error}")


def main() -> None:
    """
    Start a peer instance, attempting to bind to PEER_PORT. If the port is
    unavailable, increment the port number and retry until successful or
    interrupted.
    """
    port = PEER_PORT
    while True:
        try:
            if len(sys.argv) == 3:
                ip = sys.argv[1]
                port = int(sys.argv[2])
                peer = Peer(ip, port)
            else:
                peer = Peer("localhost", port)

            peer.start()
            break
        except KeyboardInterrupt:
            break
        except OSError as error:
            port += 1
        except Exception as error:
            print(f"Error starting peer: {error}")
            break


if __name__ == "__main__":
    main()
