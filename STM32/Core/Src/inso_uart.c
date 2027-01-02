/* UART5 on the F429 Discovery. The project ships GPIO/RCC HAL and CMSIS but
 * no UART HAL. Keep ownership of this peripheral here, including its vector. */
#include "inso_uart.h"
#include "main.h"

static InsoParser parser;
static volatile InsoSample latest;
static volatile uint32_t received_at;
static volatile uint32_t frames, uart_errors, busy_replies;
static volatile bool valid;
/* Keep both edges of a click even when a frame takes several sample periods.
 * The interrupt is the only producer. The GUI masks it briefly during a pop. */
static volatile InsoSample pending[INSO_QUEUE_SIZE];
static volatile unsigned head, count;
static volatile bool gap;
/* One-byte indices wrap at 256. Keep one free slot to distinguish full. */
static volatile uint8_t tx[256], wr, rd;
static volatile uint16_t clock_epoch;
static volatile uint32_t clock_position, clock_arrival;
static volatile bool clock_pending;

/* Called inside the ISR or a short critical section. Never emit a partial frame. */
static bool enqueue(const uint8_t *frame, unsigned size)
{
    if (size > (uint8_t)(rd - wr - 1)) return false;
    for (unsigned i = 0; i < size; ++i) tx[wr++] = frame[i];
    UART5->CR1 |= USART_CR1_TXEIE;
    return true;
}

bool InsoUart_SendGame(const InsoGame *game)
{
    uint8_t data[INSO_GAME_SIZE], frame[INSO_FRAME_SIZE];
    inso_encode_game(data, game);
    unsigned size = inso_frame(frame, data, sizeof data);
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    bool queued = enqueue(frame, size);
    __set_PRIMASK(mask);
    return queued;
}

bool InsoUart_ReadClock(uint16_t *epoch, uint32_t *position, uint32_t *arrival)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    bool pending_clock = clock_pending;
    if (pending_clock) {
        *epoch = clock_epoch;
        *position = clock_position;
        *arrival = clock_arrival;
        clock_pending = false;
    }
    __set_PRIMASK(mask);
    return pending_clock;
}

void InsoUart_Init(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_UART5_CLK_ENABLE();

    GPIO_InitTypeDef pin = {0};
    pin.Mode = GPIO_MODE_AF_PP;
    pin.Alternate = GPIO_AF8_UART5;
    pin.Speed = GPIO_SPEED_FREQ_HIGH;
    pin.Pull = GPIO_PULLUP;  /* Keep RX idle high when the bridge is absent. */
    pin.Pin = GPIO_PIN_2;
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOC, &pin);

    /* APB1, oversampling by 16, 8 data bits, no parity, one stop bit.
     * BRR is the rounded peripheral clock / baud in this mode. */
    UART5->CR1 = 0;
    UART5->CR2 = 0;
    UART5->CR3 = 0;
    UART5->BRR = (HAL_RCC_GetPCLK1Freq() + INSO_BAUD / 2) / INSO_BAUD;
    UART5->CR1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_TE | USART_CR1_RXNEIE;
    HAL_NVIC_SetPriority(UART5_IRQn, 7, 0);
    HAL_NVIC_EnableIRQ(UART5_IRQn);
}

void UART5_IRQHandler(void)
{
    uint32_t sr = UART5->SR;
    const uint32_t errors = USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE;
    if (sr & (USART_SR_RXNE | errors)) {
        /* On F4, reading SR then DR clears RXNE and receiver errors. */
        uint8_t byte = (uint8_t)UART5->DR;
        uint8_t payload[INSO_SAMPLE_SIZE];
        int size = 0;
        if (sr & errors) {
            parser.used = 0;
            ++uart_errors;
        } else size = inso_parse(&parser, byte, 0, payload);
        if (size == INSO_CLOCK_SIZE) {
            clock_epoch = inso_u16(payload);
            clock_position = inso_u32(payload + 2);
            clock_arrival = HAL_GetTick();
            clock_pending = true;
        } else if (size == INSO_SAMPLE_SIZE) {
            uint32_t now = HAL_GetTick();
            if (count == INSO_QUEUE_SIZE || (valid && now - received_at >= INSO_TIMEOUT_MS)) {
                head = count = 0;
                gap = true;  /* Never replay a partial gesture after a stall. */
            }
            latest = inso_decode(payload);
            pending[(head + count) % INSO_QUEUE_SIZE] = latest;
            ++count;
            received_at = now;
            valid = true;
            ++frames;
            /* Echo only the two sequence bytes. TXE interrupts drain the
             * reply without blocking the LCD task or waiting inside the ISR. */
            uint8_t reply[INSO_ACK_SIZE + INSO_OVERHEAD];
            inso_frame(reply, payload, INSO_ACK_SIZE);
            if (!enqueue(reply, sizeof reply)) ++busy_replies;
        }
    }
    if ((sr & USART_SR_TXE) && (UART5->CR1 & USART_CR1_TXEIE)) {
        UART5->DR = tx[rd++];
        if (rd == wr) UART5->CR1 &= ~USART_CR1_TXEIE;
    }
}

bool InsoUart_Read(InsoSample *sample)
{
    /* Copy time and axes together so an interrupt cannot mix two frames.
     * Restore the caller's interrupt state before doing any application work. */
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    bool fresh = valid && HAL_GetTick() - received_at < INSO_TIMEOUT_MS;
    if (fresh) *sample = latest;
    __set_PRIMASK(mask);
    return fresh;
}

InsoReadResult InsoUart_Pop(InsoSample *sample)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    InsoReadResult result = INSO_EMPTY;
    if (valid && HAL_GetTick() - received_at >= INSO_TIMEOUT_MS) {
        valid = false;
        head = count = 0;
        gap = true;
    }
    if (gap) {
        gap = false;
        result = INSO_GAP;
    } else if (count) {
        *sample = pending[head];
        head = (head + 1) % INSO_QUEUE_SIZE;
        --count;
        result = INSO_SAMPLE;
    }
    __set_PRIMASK(mask);
    return result;
}
