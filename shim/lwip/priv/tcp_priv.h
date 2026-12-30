#pragma once
#include "../tcpip.h"
enum tcp_state { CLOSED = 0, LISTEN, SYN_SENT, SYN_RCVD, ESTABLISHED, FIN_WAIT_1, FIN_WAIT_2, CLOSE_WAIT, CLOSING, LAST_ACK, TIME_WAIT };
struct tcp_pcb { struct tcp_pcb* next; enum tcp_state state; u16_t local_port, remote_port; ip_addr_t local_ip, remote_ip; };
#ifdef __cplusplus
extern "C" {
#endif
extern struct tcp_pcb *tcp_tw_pcbs, *tcp_active_pcbs;
static inline void tcp_abort(struct tcp_pcb*) {}
#ifdef __cplusplus
}
#endif
