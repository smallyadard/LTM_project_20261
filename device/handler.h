#ifndef DEVICE_HANDLER_H
#define DEVICE_HANDLER_H
#include <stddef.h>
#include "device/runtime.h"

/* Xu ly 1 dong lenh tu controller. Khong dung socket: nhan dong, ghi ban tra loi (khong co '\n')
 * vao reply. Tach rieng de test duoc. Luon tra ve 0 (giu ket noi). */
int handler_process(device_rt_t *rt, const char *line, char *reply, size_t reply_size);

#endif
