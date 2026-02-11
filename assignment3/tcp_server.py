import sys
import random
import time
import socket
import threading

OUTPUT_FILE = "received.txt"

DEFAULT_HOST = "127.0.0.1"
DEFAULT_PORT = 8080

SEQ_NUM_SIZE = 4
CHECKSUM_SIZE = 2
DATA_SIZE = 1024
HEADER_SIZE = SEQ_NUM_SIZE + CHECKSUM_SIZE
PACKET_SIZE = HEADER_SIZE + DATA_SIZE

CHECKSUM_VALUE = 65535
SOCKET_TIMEOUT = 1.0
RTT_DELAY = 0.1
LOSS_PROBABILITY = 0.01


class TCPServer:
    def __init__(self, host: str = DEFAULT_HOST, port: int = DEFAULT_PORT):
        self.host = host
        self.port = port
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.settimeout(SOCKET_TIMEOUT)
        self.seq_num = 0
        self.buffer = {}
        self.ack_thread = threading.Thread(target=self.rtt_handler, daemon=True)
        self.lock = threading.Lock()
        self.event = threading.Event()
        self.client_addr = None

    def __del__(self):
        try:
            self.socket.close()
        except Exception as error:
            print(f"[ERROR] {error}")

    def run(self):
        self.ack_thread.start()
        try:
            self.socket.bind((self.host, self.port))
            print(f"[INFO] Server listening on {self.host}:{self.port}")
        except Exception as error:
            print(f"[ERROR] {error}")
            return

        # Open for writing once to prevent overwriting on each packet
        with open(OUTPUT_FILE, "wb") as file:
            while True:
                try:
                    data, addr = self.socket.recvfrom(PACKET_SIZE)
                    with self.lock:
                        if self.client_addr is None:
                            self.client_addr = addr
                # Allow manual interruption with Ctrl+C
                except TimeoutError:
                    continue
                except Exception as error:
                    print(f"[ERROR] {error}")
                    break

                if random.random() < LOSS_PROBABILITY:
                    print(f"[DROP] {self.seq_num / DATA_SIZE}")
                    continue

                if len(data) < HEADER_SIZE:
                    print(f"[ERROR] Malformed packet size {len(data)}")
                    continue

                seq_num = int.from_bytes(data[:SEQ_NUM_SIZE])
                print(f"[RECEIVE] {seq_num / DATA_SIZE}")

                checksum = int.from_bytes(
                    data[SEQ_NUM_SIZE : SEQ_NUM_SIZE + CHECKSUM_SIZE]
                )
                payload = data[HEADER_SIZE:]
                calculated_checksum = sum(payload) % CHECKSUM_VALUE
                if checksum != calculated_checksum:
                    print(f"[ERROR] checksum failed on packet {seq_num / DATA_SIZE}")
                    continue

                # Update sequence number, buffer, and write file atomically
                with self.lock:
                    if seq_num == self.seq_num:
                        file.write(payload)
                        file.flush()
                        self.seq_num += len(payload)
                        # Deliver buffered packets in order
                        while self.seq_num in self.buffer:
                            payload = self.buffer.pop(self.seq_num)
                            file.write(payload)
                            file.flush()
                            self.seq_num += len(payload)
                        # Notify RTT handler to send ACK
                        if not self.event.is_set():
                            self.event.set()
                    elif seq_num > self.seq_num:
                        self.buffer[seq_num] = payload
                    else:
                        print(f"[DUPLICATE] {seq_num / DATA_SIZE}")

    def rtt_handler(self):
        while True:
            self.event.wait()
            self.event.clear()
            time.sleep(RTT_DELAY)
            with self.lock:
                if not self.client_addr:
                    continue
                try:
                    ack_packet = self.seq_num.to_bytes(SEQ_NUM_SIZE)
                    self.socket.sendto(ack_packet, self.client_addr)
                    print(f"[SEND] {self.seq_num / DATA_SIZE}")
                except Exception as error:
                    print(f"[ERROR] {error}")


def main():
    try:
        if len(sys.argv) == 3:
            server = TCPServer(sys.argv[1], int(sys.argv[2]))
        else:
            server = TCPServer()
        server.run()
    except KeyboardInterrupt:
        print("[ERROR] Server stopped manually")


if __name__ == "__main__":
    main()
