#ifndef _TINYPOT_PROCESS_H_
#define _TINYPOT_PROCESS_H_

#include <stdbool.h>
#include "tinypot_counter.h"

typedef enum
{
    login,
    shtup,
    yawn,
    collect,
}
Mode;

void process_init(void);
void process_destroy(void);
void process_report(void);
int process_connection (Mode mode, int con_num, int port_num, int socketFD);
char* my_time (void);

#endif /* _TINYPOT_PROCESS_H_ */
