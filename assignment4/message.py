"""
Assumes that all file names are within 64 bytes.
Data chunks are 1024 bytes plus header information.
Each message starts with a 1-byte character indicating the message type.
messages can be created through normal class instantiation which will automatically
serialize the message into bytes for transmission in the self.bytes field.
Deserialization is handled via the from_bytes static method for each message class.
This method takes a bytes object and returns an instance of the corresponding message class.

Struct format legend:
! : network byte order (big-endian)
c : char (1 byte)
I : unsigned int (4 bytes)
[num]s : string (variable length)
"""

import struct

IP_SIZE = 15
FILE_NAME_SIZE = 64
DATA_SIZE = 1024

CHECKSUM = 65535


class OfferMessage:
    def __init__(self, id: tuple, files: set[str]) -> None:
        self.message_type = "O"
        self.id = id
        self.files = files
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the OfferMessage into bytes for transmission.
        The format includes the message type, peer ID (IP and port),
        and a list of file names offered by the peer.
        """
        message_format = f"!c{IP_SIZE}sI"

        ip, port = self.id
        values = [self.message_type.encode(), ip.encode(), port]
        encoded_files = [file.encode() for file in self.files]

        for file in encoded_files:
            values.append(file)
            message_format += f"{FILE_NAME_SIZE}s"

        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "OfferMessage":
        """
        Deserialize bytes into an OfferMessage object. Parses the message type,
        peer ID (IP and port), and the list of file names.
        """
        header_size = struct.calcsize(f"!c{IP_SIZE}sI")
        unpacked_header, data = (
            struct.unpack(f"!c{IP_SIZE}sI", data[:header_size]),
            data[header_size:],
        )

        ip = unpacked_header[1].decode().rstrip("\x00")
        port = unpacked_header[2]

        files = set()
        for (file_name_bytes,) in struct.iter_unpack(f"{FILE_NAME_SIZE}s", data):
            file_name = file_name_bytes.decode().rstrip("\x00")
            files.add(file_name)

        return OfferMessage((ip, port), files)


class RequestMessage:
    def __init__(self, id: tuple, file_name: str) -> None:
        self.message_type = "R"
        self.id = id
        self.file_name = file_name
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the RequestMessage into bytes for transmission.
        The format includes the message type, peer ID (IP and port),
        and the requested file name.
        """
        message_format = f"!c{IP_SIZE}sI{FILE_NAME_SIZE}s"

        ip, port = self.id
        values = [
            self.message_type.encode(),
            ip.encode(),
            port,
            self.file_name.encode(),
        ]

        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "RequestMessage":
        """
        Deserialize bytes into a RequestMessage object. Parses the message type,
        peer ID (IP and port), and the requested file name.
        """
        unpacked_data = struct.unpack(f"!c{IP_SIZE}sI{FILE_NAME_SIZE}s", data)

        ip = unpacked_data[1].decode().rstrip("\x00")
        port = unpacked_data[2]
        file_name = unpacked_data[3].decode().rstrip("\x00")

        return RequestMessage((ip, port), file_name)


class TransferMessage:
    def __init__(
        self,
        total_chunks: int,
        chunk_num: int,
        checksum: int,
        data: bytes,
    ) -> None:
        self.message_type = "T"
        self.total_chunks = total_chunks
        self.chunk_num = chunk_num
        self.checksum = checksum
        self.data = data
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the TransferMessage into bytes for transmission.
        The format includes the message type, total number of chunks,
        chunk number, checksum, and the data chunk.
        """
        message_format = f"!c" + "III" + f"{DATA_SIZE}s"

        values = [
            self.message_type.encode(),
            self.total_chunks,
            self.chunk_num,
            self.checksum,
            self.data,
        ]

        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "TransferMessage":
        """
        Deserialize bytes into a TransferMessage object. Parses the message type,
        total number of chunks, chunk number, checksum, and the data chunk.
        """
        unpacked_data = struct.unpack(f"!c" + "III" + f"{DATA_SIZE}s", data)

        total_chunks = unpacked_data[1]
        chunk_num = unpacked_data[2]
        checksum = unpacked_data[3]
        file_data = unpacked_data[4].rstrip(b"\x00")

        return TransferMessage(total_chunks, chunk_num, checksum, file_data)


class AcknowledgmentMessage:
    def __init__(self, ack_num: int = 0) -> None:
        self.message_type = "A"
        self.ack_num = ack_num
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the AcknowledgmentMessage into bytes for transmission.
        The format includes the message type and the acknowledgment number.
        """
        message_format = f"!cI"
        values = [self.message_type.encode(), self.ack_num]
        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "AcknowledgmentMessage":
        """
        Deserialize bytes into an AcknowledgmentMessage object. Parses the
        message type and the acknowledgment number.
        """
        unpacked_data = struct.unpack(f"!cI", data)

        ack_num = unpacked_data[1]

        return AcknowledgmentMessage(ack_num)


class LookupMessage:
    def __init__(self, id: tuple[str, int]) -> None:
        self.message_type = "L"
        self.id = id
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the LookupMessage into bytes for transmission.
        The format includes the message type and the peer ID (IP and port).
        """
        message_format = f"!c{IP_SIZE}sI"
        ip, port = self.id
        values = [self.message_type.encode(), ip.encode(), port]
        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "LookupMessage":
        """
        Deserialize bytes into a LookupMessage object. Parses the message type
        and the peer ID (IP and port).
        """
        unpacked_data = struct.unpack(f"!c{IP_SIZE}sI", data)

        ip = unpacked_data[1].decode().rstrip("\x00")
        port = unpacked_data[2]

        return LookupMessage((ip, port))


# These two message classes are used to communicate between peers and the central server
class NetworkMessage:
    def __init__(self, id: tuple[str, int]) -> None:
        self.message_type = "N"
        self.id = id
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the NetworkMessage into bytes for transmission.
        The format includes the message type and the peer ID (IP and port).
        """
        message_format = f"!c{IP_SIZE}sI"

        ip, port = self.id
        values = [self.message_type.encode(), ip.encode(), port]

        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "NetworkMessage":
        """
        Deserialize bytes into a NetworkMessage object. Parses the message type
        and the peer ID (IP and port).
        """
        unpacked_data = struct.unpack(f"!c{IP_SIZE}sI", data)

        ip = unpacked_data[1].decode().rstrip("\x00")
        port = unpacked_data[2]

        return NetworkMessage((ip, port))


class PeerMessage:
    def __init__(self, peers: set) -> None:
        self.message_type = "P"
        self.peers = peers
        self.bytes = self.to_bytes()

    def to_bytes(self) -> bytes:
        """
        Serialize the PeerMessage into bytes for transmission.
        The format includes the message type and a list of peer IDs (IP and port).
        """
        message_format = f"!c"
        values = [self.message_type.encode()]

        for ip, port in self.peers:
            encoded_ip = ip.encode()
            message_format += f"{IP_SIZE}sI"
            values.extend([encoded_ip, port])

        return struct.pack(message_format, *values)

    @staticmethod
    def from_bytes(data: bytes) -> "PeerMessage":
        """
        Deserialize bytes into a PeerMessage object. Parses the message type
        and the list of peer IDs (IP and port).
        """
        header_size = struct.calcsize(f"!c")
        data = data[header_size:]
        peers = set()

        for ip, port in struct.iter_unpack(f"!{IP_SIZE}sI", data):
            ip = ip.decode().rstrip("\x00")
            peers.add((ip, port))

        return PeerMessage(peers)
