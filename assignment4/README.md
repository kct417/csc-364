# P2P NFS

## Usage

```
py network.py
```

```
py peer.py
```

```
py peer.py <ip> <port>
```

## Details

-   You must start the network before the peers
-   You can start as many peers as you want with `py peer.py` which will default to `localhost:6000` and increment the port by 1 each time a new peer is added
-   The network is defined to be `localhost:5000`. If you wish to change this then edit the global constants at the top of `network.py`
-   If creating more than three of the default peers when running `py peer.py` you will need to populate the folder `<ip>-<port>` that is created with the files that you would like to share
-   Each peer will periodically check the folder corresponding to their ip and port and update their list of files available to offer (peers will not be able to request for these files until then)
-   You can create the folder in advance and populate it if you already know which ip and port you will use
-   The file name size is assumed to be a max of 64 bytes
