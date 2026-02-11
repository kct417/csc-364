import struct
import socket
import threading

import message

# Network configuration
ADDRESS = "localhost"
PORT = 5000

SOCKET_TIMEOUT = 1

# Constants from message module
DATA_SIZE = message.DATA_SIZE
IP_SIZE = message.IP_SIZE


class Network:
    def __init__(self):
        self.running = False

        self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.socket.settimeout(SOCKET_TIMEOUT)
        self.socket.bind((ADDRESS, PORT))
        self.socket.listen()

        self.peers = set()
        self.lock = threading.Lock()

    def __del__(self) -> None:
        try:
            self.socket.close()
        except Exception as error:
            print(f"Error closing network socket: {error}")

    def start(self) -> None:
        """
        Start the network to accept incoming peer connections.
        Listens for incoming connections and spawns a new thread to handle each
        message.
        """
        self.running = True
        print(f"Network started at {ADDRESS}:{PORT}")

        while self.running:
            try:
                conn, addr = self.socket.accept()
                threading.Thread(
                    target=self.handle_message, args=(conn, addr), daemon=True
                ).start()
            except TimeoutError:
                continue
            except KeyboardInterrupt:
                self.running = False
            except Exception as error:
                print(f"Error accepting connections: {error}")

    def handle_message(self, soc: socket.socket, addr: tuple[str, int]) -> None:
        """
        Handle an incoming message from a peer. Receives the message,
        registers the peer, and sends back the list of known peers.
        """
        try:
            data = soc.recv(struct.calcsize(f"!c{IP_SIZE}sI"))
            type_size = struct.calcsize("!c")
            message_type = struct.unpack("!c", data[:type_size])[0].decode()

            # This should never happen
            if message_type != "N":
                print(f"Invalid registration message from {addr}")
                soc.close()
                return

            network_message = message.NetworkMessage.from_bytes(data)

            with self.lock:
                self.peers.add(network_message.id)
            print(f"Peer registered: {network_message.id}")
        except Exception as error:
            print(f"Error receiving data: {error}")
            soc.close()
            return

        try:
            peer_message = message.PeerMessage(self.peers)
            soc.send(peer_message.bytes)
        except Exception as error:
            print(f"Error handling peer {addr}: {error}")
        finally:
            soc.close()


def main() -> None:
    network = Network()
    network.start()


if __name__ == "__main__":
    main()
