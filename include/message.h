/* ---------------- message.h ---------------- */
/* Interface for src/message.c — declarations match its definitions. */
#ifndef MESSAGE_H
#define MESSAGE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

bool df_msg_request_close(void);
void df_msg_set_initializing(bool value);
void df_msg_set_hover_delay(unsigned msec);
bool df_msg_init(void);
void df_msg_post(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
int df_msg_send(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
void df_msg_handshake(void);
bool df_msg_dispatch(void);

DF_MsgState *df_msg_state(void);


#ifdef __cplusplus
}
#endif

#endif /* MESSAGE_H */
