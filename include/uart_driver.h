#pragma once

#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/irq.h"
#include "hardware/sync.h"   // save_and_disable_interrupts / restore_interrupts
#include "ring_buffer.h"
#include <cstdint>

/* UART ピン例（参考）
UART0: TX=GPIO0/12/16  RX=GPIO1/13/17
UART1: TX=GPIO4/8      RX=GPIO5/9
*/

#ifndef UART_TX_PIN
#define UART_TX_PIN 0
#endif
#ifndef UART_RX_PIN
#define UART_RX_PIN 1
#endif


class UartDriver {
public:
    // ctor: デフォルトは uart0, 115200, GPIO0/1
    UartDriver(uart_inst_t* uart_id = uart0,
               uint32_t baudrate = 115200,
               uint tx_pin = UART_TX_PIN, uint rx_pin = UART_RX_PIN,
               uint data_bits = 8, uint stop_bits = 1,
               uart_parity_t parity = UART_PARITY_NONE);

    // 書き込み（ブロッキング）
    void write(char c);
    void write(const char* s);

    // 非ブロッキング書き込み（バッファが満杯なら false を返す）
    bool write_nonblocking(char c);

    // 読み出し（バッファにデータがあれば true）
    bool read(uint8_t &out);

private:
    uart_inst_t* uart;
    int irq_num;
    uint tx_pin;
    uint rx_pin;

    // バッファ（サイズは必要に応じて変更可能）
    RingBuffer<uint8_t, 256> rxbuf;
    RingBuffer<uint8_t, 256> txbuf;

    // インスタンス参照（UART0/1それぞれ）
    static UartDriver* uart0_instance;
    static UartDriver* uart1_instance;

    // 割り込みハンドラ（static -> instance に dispatch）
    static void irq_handler_0();
    static void irq_handler_1();
    void on_irq();

    // 内部ユーティリティ
    void enable_tx_irq(bool ena);
};
