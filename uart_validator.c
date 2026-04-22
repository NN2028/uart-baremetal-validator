/**
 * @file uart_validator.c
 * @author Noam Naymark
 * @email noam.naymark@gmail.com
 * @date April 2024
 * @brief Bare metal RISC-V UART validation tool using non blocking I/O.
 * @details This utility configures a Linux serial interface to transmit and
 * receive validation signals using the termios API and poll() multiplexing.
 * Designed for robust timeout handling and memory safe buffer extraction.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>    // File control definitions (open, O_RDWR)
#include <termios.h>  // POSIX terminal control definitions
#include <unistd.h>   // UNIX standard function definitions (read, write, close)
#include <poll.h>     // I/O multiplexing
#include <errno.h>    // Error number definitions

// ==========================================
// PORT CONFIGURATION
// Physical Board: Usually "/dev/ttyUSB0" or "/dev/ttyS0"
// Virtual Simulation (socat): Update to the /dev/pts/X path provided by socat.
// ==========================================
#define SERIAL_PORT "/dev/ttyUSB0"
//#define SERIAL_PORT "/dev/pts/2"
#define TIMEOUT_MS 5000

/**
 * configure_uart
 * Configures the hardware rules (Baud, 8N1) and software rules (Raw Mode).
 */
int configure_uart(int fd) {
    struct termios tty;

    // Retrieve current settings to modify them safely
    if (tcgetattr(fd, &tty) != 0) {
        perror("FATAL ERROR: tcgetattr failed to read port settings");
        return -1;
    }

    // ==========================================
    // 1. HARDWARE RULES (8N1 Configuration)
    // ==========================================
    cfsetispeed(&tty, B115200); // Input baud rate
    cfsetospeed(&tty, B115200); // Output baud rate

    tty.c_cflag &= ~CSIZE;      // Clear current data size setting
    tty.c_cflag |= CS8;         // 8 data bits
    tty.c_cflag &= ~PARENB;     // No parity bit
    tty.c_cflag &= ~CSTOPB;     // 1 stop bit
    tty.c_cflag |= CREAD | CLOCAL; // Enable receiver, ignore modem control lines

    // ==========================================
    // 2. SOFTWARE RULES (Raw Mode)
    // ==========================================
    // Disable Canonical mode, echo, and terminal-generated signals (Ctrl+C)
    tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

    // Disable software flow control and carriage-return translation
    tty.c_iflag &= ~(IXON | IXOFF | IXANY | ICRNL | IGNBRK);

    // Disable output processing (send raw bytes)
    tty.c_oflag &= ~OPOST;

    // ==========================================
    // 3. I/O TIMEOUT DEFENSE
    // By setting VMIN and VTIME to 0, read() will instantly return 0 if the
    // buffer is empty, rather than freezing or inheriting legacy UNIX defaults.
    // The actual waiting period is completely delegated to the poll() system call.
    // ==========================================
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 0;

    // Apply the settings immediately (TCSANOW)
    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        perror("FATAL ERROR: tcsetattr failed to apply port settings");
        return -1;
    }

    return 0;
}

int main() {
    // ---------------------------------------------------------
    // 1. GRACEFUL INITIALIZATION
    // O_RDWR: Read/Write access.
    // O_NOCTTY: Prevents the port from becoming the controlling terminal.
    // ---------------------------------------------------------
    int fd = open(SERIAL_PORT, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        perror("FATAL ERROR: Could not open serial port");
        return EXIT_FAILURE;
    }

    if (configure_uart(fd) < 0) {
        fprintf(stderr, "FATAL ERROR: UART configuration failed.\n");
        close(fd);
        return EXIT_FAILURE;
    }

    // ---------------------------------------------------------
    // 2. TRANSMIT TEST MESSAGE
    // ---------------------------------------------------------
    const char *test_msg = "ACT_SYNC_START\n";
    printf("Transmitting: %s", test_msg);

    ssize_t bytes_written = write(fd, test_msg, strlen(test_msg));
    if (bytes_written < 0) {
        perror("ERROR: Failed to write to hardware interface");
        close(fd);
        return EXIT_FAILURE;
    }

    // ---------------------------------------------------------
    // 3. NON-BLOCKING I/O WAIT (Using poll for hardware interrupts)
    // ---------------------------------------------------------
    struct pollfd fds[1];
    fds[0].fd = fd;           // Watch our specific UART pipe
    fds[0].events = POLLIN;   // Wake program ONLY if data comes IN

    printf("Waiting for bare metal response (Timeout: %dms)...\n", TIMEOUT_MS);

    // Sleep until hardware interrupts OR 5000ms timer expires
    int poll_result = poll(fds, 1, TIMEOUT_MS);

    // ---------------------------------------------------------
    // 4. RECEIVE, MEMORY SAFE PRINT, AND ERROR HANDLE
    // ---------------------------------------------------------
    if (poll_result < 0) {
        perror("ERROR: poll() system call interrupted");
    }
    else if (poll_result == 0) {
        printf("TIMEOUT: No response received from RISC-V board.\n");
    }
    else {
        // Data is present. Verify the kernel flag is exactly POLLIN.
        if (fds[0].revents & POLLIN) {
            char rx_buffer[256];

            // Read data. Cap the read at 255 to prevent stack overflow.
            ssize_t bytes_read = read(fd, rx_buffer, sizeof(rx_buffer) - 1);

            if (bytes_read > 0) {
                // Manually inject Null-Terminator for memory-safe printing
                rx_buffer[bytes_read] = '\0';
                printf("SUCCESS - Received: %s\n", rx_buffer);
            } else if (bytes_read < 0) {
                perror("ERROR: read() failed to retrieve data");
            }
        }
    }

    // Graceful OS cleanup
    close(fd);
    printf("Hardware interface closed cleanly. Exiting.\n");
    return EXIT_SUCCESS;
}
