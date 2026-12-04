/*
 * This file is part of Betaflight.
 *
 * Betaflight is free software. You can redistribute this software
 * and/or modify this software under the terms of the GNU General
 * Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later
 * version.
 *
 * Betaflight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

#include <ctype.h>
#include <string.h>

#include "platform.h"

#if defined(USE_OSD) && defined(USE_UART_MSG_DISPLAY)

#include "common/time.h"

#include "io/serial.h"
#include "io/uart_msg_display.h"

#include "osd/osd.h"

// The payload sends one message each second. If two seconds pass without a
// completed message, the payload is considered absent and "NO PAYLOAD" is shown.
#define UART_MSG_DISPLAY_TIMEOUT_US 2000000

static serialPort_t *uartMsgDisplayPort = NULL;

// Bytes accumulate here until a null terminator completes a message.
static char rxMessageBuffer[UART_MSG_DISPLAY_BUFFER_SIZE];
static uint8_t rxMessageIndex = 0;

// Last completed message, read by the OSD element.
static char uartMsgDisplayMessage[UART_MSG_DISPLAY_BUFFER_SIZE];

// Time of the last completed message. Valid only while uartMsgDisplayPayloadPresent is true.
static timeUs_t uartMsgDisplayLastMessageUs = 0;
// False until the first message is completed, and again after the timeout.
static bool uartMsgDisplayPayloadPresent = false;

void uartMsgDisplayInit(void)
{
    const serialPortIdentifier_e port = osdConfig()->uart_msg_uart;
    if (port == SERIAL_PORT_NONE) {
        return;
    }

    uartMsgDisplayPort = openSerialPort(port, FUNCTION_UART_MSG_DISPLAY, NULL, NULL,
        115200, MODE_RX, SERIAL_NOT_INVERTED | SERIAL_STOPBITS_2 | SERIAL_PARITY_NO);
}

void uartMsgDisplayUpdate(timeUs_t currentTimeUs)
{
    if (!uartMsgDisplayPort) {
        return;
    }

    while (serialRxBytesWaiting(uartMsgDisplayPort)) {
        const uint8_t c = serialRead(uartMsgDisplayPort);

        if (c == '\0') {
            if (rxMessageIndex > 0) {
                rxMessageBuffer[rxMessageIndex] = '\0';
                strcpy(uartMsgDisplayMessage, rxMessageBuffer);
                rxMessageIndex = 0;
                uartMsgDisplayLastMessageUs = currentTimeUs;
                uartMsgDisplayPayloadPresent = true;
            }
            continue;
        }

        if (isprint(c) && rxMessageIndex < UART_MSG_DISPLAY_BUFFER_SIZE - 1) {
            rxMessageBuffer[rxMessageIndex++] = (char)c;
        }
    }

    // Do the timeout check here, on each task run, and keep the result.
    // The microsecond timer wraps, so a comparison made a long time after
    // the last message would give an incorrect result.
    if (uartMsgDisplayPayloadPresent && cmpTimeUs(currentTimeUs, uartMsgDisplayLastMessageUs) > UART_MSG_DISPLAY_TIMEOUT_US) {
        uartMsgDisplayPayloadPresent = false;
    }
}

const char *uartMsgDisplayGetMessage(void)
{
    // Also the result when no port is configured or no message has arrived since boot.
    return uartMsgDisplayPayloadPresent ? uartMsgDisplayMessage : "NO PAYLOAD";
}

#endif
