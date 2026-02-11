#include <stdio.h>

#include <mustang_chat.h>

int main(int argc, char *argv[])
{
    if (argc != 3)
    {
        fprintf(stderr, "Usage: %s <host_address> <port>\n", argv[0]);
        return 1;
    }
    return mc_run_server(argv[1], argv[2]);
}
