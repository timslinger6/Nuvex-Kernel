#ifndef NUVEX_SERIAL_H
#define NUVEX_SERIAL_H
void nuvex_serial_initialize(void);
void nuvex_serial_write_char(char character);
void nuvex_serial_write(const char *text);
void nuvex_serial_panic_write_char(char character);
void nuvex_serial_panic_write(const char *text);
int nuvex_serial_read_char(void);
#endif
