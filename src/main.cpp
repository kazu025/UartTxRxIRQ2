#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "uart_driver.h"

int led_init() {
    if (cyw43_arch_init()) {
        printf("cyw43_arch_init() error!\n");
        return -1;
    }
    return 0;
}
void led_sw() {
    static bool flag = true;
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, flag);
    flag = !flag;
}

int main() {
    stdio_init_all();
    if (led_init() < 0) return -1;

    // uart0, 115200bps, TX:GPIO0, RX:GPIO1, data:8bit stop:1bit parity:none
    UartDriver uart0_driver(uart0, 115200, 0, 1);

    sleep_ms(3000);
    printf("UART TX/RX RingBuffer Test\r\n");

    while (true) {
        uint8_t c;
        if (uart0_driver.read(c)) {
            uart0_driver.write(c);      // エコー
            uart0_driver.write("\r\n");  // 改行（ターミナル側で CRLF が必要なら "\r\n" を送る）
            printf("%c\r\n", c);
            led_sw();
        }
        sleep_ms(1);
    }
}
