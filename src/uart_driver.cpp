#include "uart_driver.h"

// static インスタンス実体
UartDriver* UartDriver::uart0_instance = nullptr;
UartDriver* UartDriver::uart1_instance = nullptr;

UartDriver::UartDriver(uart_inst_t* uart_id, uint32_t baudrate, uint tx_pin_arg, uint rx_pin_arg,
                       uint data_bits, uint stop_bits, uart_parity_t parity)
    : uart(uart_id), irq_num(0), tx_pin(tx_pin_arg), rx_pin(rx_pin_arg)
{
    // UART ハード初期化
    uart_init(uart, baudrate);

    // GPIO を UART 用に設定（RP2040 共通）
	gpio_set_function(tx_pin, UART_FUNCSEL_NUM(uart, tx_pin));
	gpio_set_function(rx_pin, UART_FUNCSEL_NUM(uart, rx_pin));

    uart_set_format(uart, data_bits, stop_bits, parity);
    uart_set_hw_flow(uart, false, false); // RTS:無効 CTS:無効
    uart_set_fifo_enabled(uart, true);		// H/W FIFOを有効にする

    // インスタンス登録と IRQ 設定
    if (uart == uart0) {
        irq_num = UART0_IRQ;
        uart0_instance = this;
        irq_set_exclusive_handler(UART0_IRQ, irq_handler_0);
    } else {
        irq_num = UART1_IRQ;
        uart1_instance = this;
        irq_set_exclusive_handler(UART1_IRQ, irq_handler_1);
    }

    // 受信割り込みのみ有効化（TX はデータがあるときに有効化）
    uart_set_irq_enables(uart, true, false);
    irq_set_enabled(irq_num, true);
}

// static thunks
void UartDriver::irq_handler_0() {
    if (uart0_instance) uart0_instance->on_irq();
}
void UartDriver::irq_handler_1() {
    if (uart1_instance) uart1_instance->on_irq();
}

void UartDriver::on_irq() {
	uint32_t mis = uart_get_hw(uart)->mis;
    if (mis & (UART_UARTMIS_RXMIS_BITS | UART_UARTMIS_RTMIS_BITS | UART_UARTMIS_RXMIS_BITS)) {
        // nothing special here; we'll continue to drain RX
    }	
    // 受信: RX FIFO -> rxbuf
    while (uart_is_readable(uart)) {
        uint8_t c = uart_getc(uart);
		if(c < 0) break;
		uint8_t ch = static_cast<uint8_t>(c);
        // ISR 内からバッファに push（軽い処理）
        // push が false（full）ならデータは破棄する（必要ならカウントを追加して通知）
        (void)rxbuf.push_from_isr(ch);
    }

    // 送信: TX FIFO が空いていれば txbuf から送り出す
    while (uart_is_writable(uart)) {
        uint8_t ch;
        // txbuf.pop は ISR とメイン双方から呼ばれるので、安全にアクセスするため
        // pop はここ（ISR）でのみ呼ばれるため直接 pop してよい（push は main 側でクリティカル）
        if (txbuf.pop_from_isr(ch)) {
            uart_putc_raw(uart, ch);
        } else {
            // もう送るデータが無い -> TX 割り込みを無効化（RX は残す）
            uart_set_irq_enables(uart, true, false);
            break;
        }
    }
}

// ユーザーAPI（ブロッキング write）
void UartDriver::write(char c) {
    // バッファが満杯なら待つ（ブロッキング）。待ち方は sleep_ms を入れて CPU を休める。
    while (true) {
        // クリティカルにして一度だけ push を試す（ISR との競合回避）
        uint32_t state = save_and_disable_interrupts();
        bool ok = txbuf.push(static_cast<uint8_t>(c));
        restore_interrupts(state);
        if (ok) break;
        // 待機（busy を避ける）
        sleep_ms(1);
    }

    // TX 割り込みを有効にして送信を開始させる
    enable_tx_irq(true);
}

void UartDriver::write(const char* s) {
    while (*s) write(*s++);
}

// 非ブロッキング write（満杯なら false を返す）
bool UartDriver::write_nonblocking(char c) {
    uint32_t state = save_and_disable_interrupts();
    bool ok = txbuf.push(static_cast<uint8_t>(c));
    restore_interrupts(state);

    if (!ok) return false;

    enable_tx_irq(true);
    return true;
}

// 読み出し（メイン側で呼ぶことを想定）
bool UartDriver::read(uint8_t &out) {
    // pop は ISR 側でも push するのでクリティカルにする
    uint32_t state = save_and_disable_interrupts();
    bool ok = rxbuf.pop(out);
    restore_interrupts(state);
    return ok;
}

void UartDriver::enable_tx_irq(bool ena) {
    // RX は常に有効のままにする（true）
    uart_set_irq_enables(uart, true, ena);
}
