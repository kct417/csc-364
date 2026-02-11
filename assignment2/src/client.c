#include <stdio.h>

#include <mustang_chat.h>

int main(int argc, char *argv[])
{
    if (argc != 4)
    {
        fprintf(stderr, "Usage: %s <host_address> <port> <username>\n", argv[0]);
        return 1;
    }
    return mc_run_client(argv[1], argv[2], argv[3]);
}
