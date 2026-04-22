# UART Bare Metal Validator

A robust Linux system utility written in C to configure, transmit, and validate bare metal hardware responses over a serial UART connection. This tool utilizes the `termios` API and non blocking I/O multiplexing to ensure fault tolerant communication with RISC-V targets.

## Design Decisions: I/O & Timeout Mechanisms

Hardware communication requires strict fault tolerance. If the board crashes or the UART cable is disconnected, the host program must not hang indefinitely or panic.

**1. Why `poll()` was chosen over blocking I/O:**
* Standard `read()` will block forever if the hardware fails.
* Pure non blocking I/O (`O_NONBLOCK`) prevents hanging, but requires polling the CPU in a `while` loop, artificially spiking CPU usage.
* `poll()` acts as a kernel level hardware interrupt. It safely puts the process into `TASK_INTERRUPTIBLE` sleep until an electrical pulse arrives or the 5000ms timer expires, guaranteeing a graceful failure with 0% CPU waste.

**2. Memory Safe Buffer Strategy:**
Data extraction relies on a 256-byte stack array. The `read()` system call is strictly limited to `sizeof(rx_buffer) - 1`. This defensive boundary ensures the final slot in the array is preserved, allowing the manual injection of a `\0` null terminator. This prevents `printf` from overflowing the buffer and causing segmentation faults when handling raw electrical bytes.

**3. Defensive `VMIN` Initialization:**
Legacy UNIX systems overlap the `VEOF` and `VMIN` memory slots in the `termios` array. To prevent the program from inheriting a default `VMIN` of 4 (which would cause `read` to freeze waiting for bytes that may never arrive), `VMIN` and `VTIME` are explicitly zeroed out. The timeout logic is fully delegated to `poll()`.

## Build and Run Instructions

### Prerequisites
* A Linux environment (e.g., Ubuntu).
* GCC compiler installed (`sudo apt install build-essential`).
* `socat` installed for virtual hardware simulation (`sudo apt install socat`).

### 1. Compilation
Compile the program using GCC:
`bash
gcc -o uart_validator uart_validator.c -Wall
`
*(Alternatively, if using the included Makefile, simply run `make`)*

### 2. Hardware Simulation Setup (Virtual Cable)
To test the software without a physical RISC-V board, you can simulate a physical UART connection using `socat`. Open a new terminal and run:
`bash
socat -d -d pty,raw,echo=0 pty,raw,echo=0
`
*Note the output. It will provide two linked virtual device paths (e.g., `/dev/pts/2` and `/dev/pts/3`).*

### 3. Execution
Update the `SERIAL_PORT` macro at the top of `uart_validator.c` to match the first virtual port (e.g., `/dev/pts/2`), recompile, and run the validator:
`bash
./uart_validator
`
The program will transmit the test message and wait for up to 5 seconds for a response.

### 4. Simulating the Hardware Response
While the validator is waiting, open a separate terminal and send a test string into the second virtual port (e.g., `/dev/pts/3`) to simulate the RISC-V hardware responding:
`bash
echo "M-MODE_ACT_PASS" > /dev/pts/3
`

---

## Expected Validation Output

When the validator successfully synchronizes with the RISC-V bare metal firmware, the terminal output will look like this:

`text
$ ./uart_validator
Transmitting: ACT_SYNC_START
Waiting for bare metal response (Timeout: 5000ms)...
SUCCESS - Received: M-MODE_ACT_PASS

Hardware interface closed cleanly. Exiting.
`

## Validation Execution (Visual Proof)
Below is a demonstration of the validator successfully catching the simulated bare metal response using the `socat` virtual serial pipeline:

![Terminal Execution Output](assets/test_execution.png)

---

## References & Acknowledgments
The architectural decisions for the I/O multiplexing and the `termios` API configuration in this project were heavily informed by **The Linux Programming Interface** (TLPI) by Michael Kerrisk.
* *Chapter 62 (Terminals)* was referenced for the deliberate zeroing of `VMIN` and `VTIME` to bypass legacy Canonical mode defaults.
* *Chapter 63 (Alternative I/O Models)* was referenced for the architectural choice of `poll()` over pure CPU-spinning non-blocking I/O.

## Author
**[Noam Naymark]**
* Email: noam.naymark@gmail.com
* GitHub: [@NN2028](https://github.com/NN2028)

## License
This project is licensed under the MIT License - see the LICENSE file for details.
