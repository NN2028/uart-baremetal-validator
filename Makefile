CC = gcc
CFLAGS = -Wall -Wextra -O2

all: uart_validator

uart_validator: uart_validator.c
	$(CC) $(CFLAGS) -o uart_validator uart_validator.c

clean:
	rm -f uart_validator
