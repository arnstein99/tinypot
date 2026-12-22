static const char* version = "2.8.0";

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/poll.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "tinypot_process.h"

int main(int argc, char* argv[])
{
    Mode mode = login;
    int socketFD;
    int port_num;
    int index;
    char* listening_address_arg;
    int con_num;
    int iarg;
    int num_ports, num_ports_requested;
    int* port_array;
    struct pollfd* pds;

    printf("Program tinypot version %s\n", version);
    fflush(stdout);

    listening_address_arg = "";
    switch(argc)
    {
    case 1:
    case 2:
        fprintf(stderr,
            "Usage: tinypot -shtup    [address|-] portnum portnum ...\n"
            "       tinypot -yawn     [address|-] portnum portnum ...\n"
            "       tinypot -collect  [address|-] portnum portnum ...\n"
            "       tinypot           [address|-] portnum portnum ...\n");
        exit(EXIT_FAILURE);
        break;
    default:
        break;
    }

    /* Process option, if any. */
    if ((argv[1][0] == '-') && (argv[1][1] != '\0'))
    {
        if (strcmp("-shtup", argv[1]) == 0)
        {
            mode = shtup;
        }
        else if (strcmp("-yawn", argv[1]) == 0)
        {
            mode = yawn;
        }
        else if (strcmp("-collect", argv[1]) == 0)
        {
            mode = collect;
        }
        else
        {
            fprintf(stderr,
                "Usage: tinypot [-shtup] [address|-] portnum portnum ...\n");
            exit(EXIT_FAILURE);
        }
        ++argv;
        --argc;
    }

    listening_address_arg = argv[1];
    if (strcmp(listening_address_arg, "-") == 0)
    {
        listening_address_arg = "*";
    }
    num_ports_requested = argc - 2;
    if ((port_array = (int*)malloc(num_ports_requested * sizeof(int))) == NULL)
    {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }
    if ((pds =
        (struct pollfd*)malloc(num_ports_requested * sizeof(struct pollfd))) ==
            NULL)
    {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
    {
        perror("signal failed");
        exit(EXIT_FAILURE);
    }
    if (signal(SIGTRAP, SIG_IGN) == SIG_ERR)
    {
        perror("signal failed");
        exit(EXIT_FAILURE);
    }

    memset(pds, 0, num_ports_requested * sizeof(struct pollfd));
    num_ports = 0;
    for (iarg = 2 ; iarg < argc ; ++iarg)
    {
        char* port_arg = argv[iarg];
        if (sscanf(port_arg, "%d", &port_num) != 1)
        {
            fprintf(stderr, "Illegal numeric expression \"%s\"\n", port_arg);
            exit(EXIT_FAILURE);
        }
        struct sockaddr_in sa;
        socketFD = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (socketFD == -1)
        {
            perror("cannot create socket");
            exit(EXIT_FAILURE);
        }
        int reuse = 1;
        if (setsockopt(
            socketFD, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
        {
                perror("cannot set SO_REUSEADDR");
                exit(EXIT_FAILURE);
        }

        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons((uint16_t)port_num);

        if (strcmp(listening_address_arg, "*") == 0)
        {
                sa.sin_addr.s_addr = htonl(INADDR_ANY);
        }
        else
        {
            if ((sa.sin_addr.s_addr =
                inet_addr(listening_address_arg)) == INADDR_NONE)
            {
                fprintf(stderr,
                    "Cannot use \"%s\" with -listen.\n", listening_address_arg);
                fprintf(stderr, "Please use numbers, e.g. nn.nn.nn.nn .\n");
                exit(EXIT_FAILURE);
            }
        }

        if (bind(socketFD, (struct sockaddr *)(&sa), (socklen_t)sizeof(sa))
            == -1)
        {
            fprintf(stderr, "On port %d, ", port_num);
            perror("bind failed");
            continue;
        }

        if (listen(socketFD, 10) == -1)
        {
            perror("listen failed");
            exit(EXIT_FAILURE);
        }
        port_array[num_ports] = port_num;
        pds[num_ports].fd     = socketFD;
        pds[num_ports].events = POLLIN;
        ++num_ports;
    }

    /* Print opening message */
    printf("%s Listening on address %s, %d TCP/IP ports:\n",
        my_time(), listening_address_arg, num_ports);
    printf("    ");
    for (index = 0 ; index < num_ports ; ++index)
        printf(" %d", port_array[index]);
    printf("\n");
    fflush(stdout);

    process_init();

    con_num = 0;
    while (1)
    {
        int status = poll(pds, num_ports, -1);
        if (status < 0)
        {
            /* Accomodate the process signal handler */
            if (errno == EINTR) continue;
            perror("poll failed");
            exit(EXIT_FAILURE);
        }
        if (status == 0)
        {
            fprintf(stderr, "Unexpected 0 return from poll()\n");
            exit(EXIT_FAILURE);
        }
        for (index = 0 ; index < num_ports ; ++index)
        {
            if (pds[index].revents == 0) continue;
            if (pds[index].revents != POLLIN)
            {
                fprintf(stderr, "Unexpected revents value %d (1)\n",
                    pds[index].revents);
                exit(EXIT_FAILURE);
            }
            if (process_connection(
                mode, ++con_num, port_array[index], pds[index].fd) != 0)
            {
                /* Too many open files, probably. */
                for ( ; index < num_ports ; ++index)
                {
                    if (pds[index].revents == 0) continue;
                    close(port_array[index]);
                }
                sleep(5);
            }
        }
    }

    process_report();
    process_destroy();
    return EXIT_SUCCESS;
}
