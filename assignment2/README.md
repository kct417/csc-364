## Requirements

- Compiler: `GCC (coded with gcc 13.3.0 on WSL)`
- Compilation tool: `Make (coded with GNU Make 4.3)`

## Usage

```
make
```
- Shell Script
    - Configure server and client arguments in `server.sh` and `client.sh`
```
./server.sh
```
```
./client.sh
```
- If scripts are not executable, run:
```
chmod +x server.sh client.sh
```
- Binaries
```
./bin/server <host_str> <port_str>
```
```
./bin/client <host_str> <port_str> <username>
```

### Multiple clients

- Shell Script
    - Copy `client.sh` to another file (e.g., `client2.sh`)
    - Change the `USERNAME` variable in the new file
    - Run the new script
- Binaries
    - Open another terminal
    - Run the `client` binary with a different `username` argument

## WSL
- If running on WSL and trying to use local ip address, use the local ip address of the WSL instance
- To find the local ip address of the WSL instance, run:
```
ip addr
```

## Compilation Errors

- Try recompiling the build files from scratch:
```
make rebuild
```
- Consider updating your `GCC` and `Make` versions
- Consider cloning the repository on the Cal Poly Unix servers and compile and run it there
    - Note: I have only run locally (i.e. localhost) on the Cal Poly Unix servers

## Cleanup
```
make clean
```
- Removes the `bin`, `lib`, and `build` directories containing compiled files and build artifacts

## Code Structure

- Two static libraries `libmc_client.a` and `libmc_server.a` are compiled in the `lib` directory
- Client and server binaries link against their respective libraries
- Source code is in the `src` directory with library code in `src/lib`
- Internal header files are in `src/lib/internal` and public header files are in `include`
- Basic function documentation is provided in header files

## Code Implementation Details

### Server
- Maintains a linked list of connected clients
- Maintains a linked list of channels and their subscribers
- Received packets are dispatched to correct handlers based on packet type
- Timeout thread runs at regular intervals to disconnect inactive clients (half of timeout period)

### Client
- Maintains a linked list of subscribed channels
- Parses lines and accepts arguments
- Commands have an entry for each command type
- Erases prompt with `\r\033[K` before printing incoming messages
- Sent packets are dispatched to correct builders based on command type
- Received packets are dispatched to correct handlers based on packet type
- Keep alive thread sends periodic keep-alive packets (half of keep alive period)

### Common
- Mutexes are used for thread safety
- Signal handling for graceful termination is implemented
- Libraries are built and linked into user binaries
- User must manually terminate program after completion (e.g., `Ctrl+C`)
- Some system libraries include other header files, so not all includes are explicitly stated (e.g. `<arpa/inet.h>` includes `<netinet/in.h>` includes `<sys/socket.h>`)
- `-std=c99` flag is used for compilation on Cal Poly's Unix servers
- Compiled with `-O3` optimization flag for better performance
- Compiled with dependency generation flags for easier compilation management (`-MMD -MP`)

### Error Handling
- Error messages are printed to `stderr` where appropriate
- Functions validate input arguments and handle errors gracefully
- Memory is managed properly to avoid leaks and dangling pointers
- Socket operations are checked for errors and handled appropriately
- Thread operations are checked for errors and handled appropriately
- Thread synchronization is handled properly with mutexes
- Handles disconnections gracefully
- Handles malformed packets gracefully
- Discards text messages when no active channel is set (client left active channel)

## Limitations
- Spaces are treated as characters (no special handling)
- Special characters beside backspace are not handled and ignored (e.g. tab)
- Printable special characters are treated as normal characters (e.g. arrow keys)
- Treats single argument commands as valid with extra arguments ignored (e.g. `/list extra_arg` is treated as `/list`)
