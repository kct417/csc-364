import sys
import socket
import time
from matplotlib import pyplot as plt

import tcp_server

INPUT_FILE = "gistfile1.txt"

DEFAULT_HOST = tcp_server.DEFAULT_HOST
DEFAULT_PORT = tcp_server.DEFAULT_PORT

SEQ_NUM_SIZE = tcp_server.SEQ_NUM_SIZE
CHECKSUM_SIZE = tcp_server.CHECKSUM_SIZE
DATA_SIZE = tcp_server.DATA_SIZE
ACK_NUM_SIZE = tcp_server.SEQ_NUM_SIZE

CHECKSUM_VALUE = 65535
INITIAL_CWND = 1
INITIAL_SSTHRESH = 65535
SOCKET_TIMEOUT = 0.5

LOSS_PROBABILITY = tcp_server.LOSS_PROBABILITY


class TCPClient:
    def __init__(self, host: str = DEFAULT_HOST, port: int = DEFAULT_PORT):
        self.host = host
        self.port = port
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.settimeout(SOCKET_TIMEOUT)

        self.seq_num = 0
        self.cwnd = INITIAL_CWND
        self.ssthresh = INITIAL_SSTHRESH
        self.ack_count = {}
        self.unacked_packets = {}

        self.cwnd_history = []
        self.time_history = []
        self.retransmissions = []
        self.start_time = time.time()
        self.rtt_counter = 0

    def __del__(self):
        try:
            self.socket.close()
        except Exception as error:
            print(f"[ERROR] {error}")

    def run(self):
        with open(INPUT_FILE, "rb") as file:
            payload = None
            while True:
                while len(self.unacked_packets) < int(self.cwnd):
                    payload = file.read(DATA_SIZE)
                    if not payload:
                        break
                    self.send_packet(self.seq_num, payload)
                    print(f"[SEND] {self.seq_num/DATA_SIZE}")
                    self.unacked_packets[self.seq_num] = payload
                    self.seq_num += len(payload)

                self.receive_ack()

                if not payload and not self.unacked_packets:
                    break
        self.plot_results()

    def send_packet(self, seq_num: int, payload: bytes):
        seq_num_bytes = seq_num.to_bytes(SEQ_NUM_SIZE)
        checksum = sum(payload) % CHECKSUM_VALUE
        checksum_bytes = checksum.to_bytes(CHECKSUM_SIZE)
        packet = seq_num_bytes + checksum_bytes + payload
        try:
            self.socket.sendto(packet, (self.host, self.port))
        except Exception as error:
            print(f"[ERROR] {error}")

    def receive_ack(self):
        try:
            data, _ = self.socket.recvfrom(ACK_NUM_SIZE)
            ack_num = int.from_bytes(data)
            print(f"[RECEIVE] {ack_num/DATA_SIZE}")

            acked = [seq_num for seq_num in self.unacked_packets if seq_num < ack_num]
            for seq_num in acked:
                self.unacked_packets.pop(seq_num, None)
                self.ack_count.pop(seq_num, None)

            self.ack_count[ack_num] = self.ack_count.get(ack_num, 0) + 1
            if self.ack_count[ack_num] == 3:
                self.ssthresh = max(self.cwnd // 2, 1)
                return self.retransmit(ack_num)

            if self.cwnd < self.ssthresh:
                self.cwnd += 1
            else:
                self.cwnd += 1 / self.cwnd

            # record cwnd vs time (each ACK ≈ RTT)
            self.rtt_counter += 1
            self.cwnd_history.append(self.cwnd)
            self.time_history.append(self.rtt_counter)

        except TimeoutError:
            self.ssthresh = max(self.cwnd // 2, 1)
            self.cwnd = 1
            if not self.unacked_packets:
                return 0
            ack_num = min(self.unacked_packets.keys())
            return self.retransmit(ack_num)

        except Exception as error:
            print(f"[ERROR] {error}")
            return 1

    def retransmit(self, ack_num: int):
        while True:
            try:
                self.send_packet(ack_num, self.unacked_packets[ack_num])
                print(f"[RETRANSMIT] {ack_num/DATA_SIZE}")
                data, _ = self.socket.recvfrom(ACK_NUM_SIZE)
                self.retransmissions.append(
                    (time.time() - self.start_time, self.rtt_counter)
                )
                recv_ack = int.from_bytes(data)
                if recv_ack > ack_num:
                    acked = [
                        seq_num
                        for seq_num in self.unacked_packets
                        if seq_num < recv_ack
                    ]
                    for seq_num in acked:
                        self.unacked_packets.pop(seq_num, None)
                        self.ack_count.pop(seq_num, None)
                    print(f"[RECOVERY] {recv_ack/DATA_SIZE}")
                    return 0
            except TimeoutError:
                continue
            except Exception as error:
                print(f"[ERROR] {error}")
                return 1

    def plot_results(self):
        label = f"{int(LOSS_PROBABILITY * 100)}pct"

        # CWND vs Time (RTT)
        plt.figure()
        plt.plot(self.time_history, self.cwnd_history, marker="o")
        plt.title(
            f"Congestion Window vs Time (RTTs) - Loss {int(LOSS_PROBABILITY * 100)}%"
        )
        plt.xlabel("Time (RTT)")
        plt.ylabel("Congestion Window (packets)")
        plt.grid(True)
        cwnd_filename = f"./output/cwnd_vs_time_{label}.png"
        plt.savefig(cwnd_filename)
        print(f"[SAVED] {cwnd_filename}")
        plt.close()

        # Retransmissions vs Time
        if self.retransmissions:
            times, rtts = zip(*self.retransmissions)
            plt.figure()
            plt.plot(times, rtts, marker="x")
            plt.title(f"Retransmissions vs Time - Loss {int(LOSS_PROBABILITY * 100)}%")
            plt.xlabel("Time (s)")
            plt.ylabel("Retransmissions")
            plt.grid(True)
            retrans_filename = f"./output/retransmissions_vs_time_{label}.png"
            plt.savefig(retrans_filename)
            print(f"[SAVED] {retrans_filename}")
            plt.close()
        else:
            print("[INFO] No retransmissions recorded.")


def main():
    try:
        if len(sys.argv) == 3:
            client = TCPClient(sys.argv[1], int(sys.argv[2]))
        else:
            client = TCPClient()
        client.run()
    except KeyboardInterrupt:
        print("[ERROR] Client stopped manually")


if __name__ == "__main__":
    main()
