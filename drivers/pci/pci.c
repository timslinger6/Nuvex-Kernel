#include <stdint.h>
#include <nuvex/pci.h>
#include <nuvex/serial.h>

#define PCI_CONFIG_ADDRESS 0xCF8U
#define PCI_CONFIG_DATA 0xCFCU
#define PCI_MAX_REPORTED_DEVICES 32U

static inline void outl(uint16_t port, uint32_t value)
{
    __asm__ volatile ("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint32_t inl(uint16_t port)
{
    uint32_t value;
    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static uint32_t pci_read(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset)
{
    uint32_t address = 0x80000000U |
        ((uint32_t)bus << 16U) |
        ((uint32_t)device << 11U) |
        ((uint32_t)function << 8U) |
        ((uint32_t)offset & 0xFCU);
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

static void serial_write_hex16(uint16_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    for (int32_t shift = 12; shift >= 0; shift -= 4)
        nuvex_serial_write_char(digits[(value >> (uint32_t)shift) & 0xFU]);
}

static void serial_write_hex8(uint8_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    nuvex_serial_write_char(digits[(value >> 4U) & 0xFU]);
    nuvex_serial_write_char(digits[value & 0xFU]);
}

static void report_device(uint8_t bus, uint8_t device, uint8_t function, uint32_t id, uint32_t class_info)
{
    nuvex_serial_write("PCI: ");
    serial_write_hex8(bus);
    nuvex_serial_write(":");
    serial_write_hex8(device);
    nuvex_serial_write(".");
    serial_write_hex8(function);
    nuvex_serial_write(" vendor=0x");
    serial_write_hex16((uint16_t)(id & 0xFFFFU));
    nuvex_serial_write(" device=0x");
    serial_write_hex16((uint16_t)(id >> 16U));
    nuvex_serial_write(" class=0x");
    serial_write_hex8((uint8_t)(class_info >> 24U));
    nuvex_serial_write(" subclass=0x");
    serial_write_hex8((uint8_t)(class_info >> 16U));
    nuvex_serial_write("\n");
}

void nuvex_pci_initialize(void)
{
    uint32_t found = 0;
    uint32_t reported = 0;

    nuvex_serial_write("PCI: Scanning configuration space...\n");
    for (uint32_t bus = 0; bus < 256U; ++bus) {
        for (uint32_t device = 0; device < 32U; ++device) {
            uint32_t id = pci_read((uint8_t)bus, (uint8_t)device, 0, 0);
            if ((id & 0xFFFFU) == 0xFFFFU) continue;

            uint32_t header = pci_read((uint8_t)bus, (uint8_t)device, 0, 0x0CU);
            uint32_t functions = ((header >> 16U) & 0x80U) != 0U ? 8U : 1U;
            for (uint32_t function = 0; function < functions; ++function) {
                if (function != 0U) {
                    id = pci_read((uint8_t)bus, (uint8_t)device, (uint8_t)function, 0);
                    if ((id & 0xFFFFU) == 0xFFFFU) continue;
                }
                uint32_t class_info = pci_read((uint8_t)bus, (uint8_t)device, (uint8_t)function, 0x08U);
                ++found;
                if (reported < PCI_MAX_REPORTED_DEVICES) {
                    report_device((uint8_t)bus, (uint8_t)device, (uint8_t)function, id, class_info);
                    ++reported;
                }
            }
        }
    }

    nuvex_serial_write("PCI: Devices discovered: ");
    if (found == 0U) nuvex_serial_write("0");
    else {
        char digits[10];
        uint32_t count = 0;
        while (found != 0U && count < sizeof(digits)) {
            digits[count++] = (char)('0' + (found % 10U));
            found /= 10U;
        }
        while (count != 0U) nuvex_serial_write_char(digits[--count]);
    }
    nuvex_serial_write(".\n");
}
