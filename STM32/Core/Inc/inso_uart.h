#pragma once
#include <stdbool.h>
#include "../../../CH340/InsoLink/src/InsoLink.h"

#ifdef __cplusplus
extern "C" {
#endif

void InsoUart_Init(void);
bool InsoUart_SendGame(const InsoGame *game);
bool InsoUart_ReadClock(uint16_t *epoch, uint32_t *position, uint32_t *arrival);
/* Task context. Returns false before the first packet or after 250 ms of
 * silence. The latest state is a snapshot, not a queue of button events. */
bool InsoUart_Read(InsoSample *sample);

/* One GUI consumer. A gap cancels any active gesture before resuming. */
enum { INSO_QUEUE_SIZE = 24, INSO_TIMEOUT_MS = 250 };
typedef enum { INSO_EMPTY, INSO_SAMPLE, INSO_GAP } InsoReadResult;
InsoReadResult InsoUart_Pop(InsoSample *sample);

#ifdef __cplusplus
}
#endif
