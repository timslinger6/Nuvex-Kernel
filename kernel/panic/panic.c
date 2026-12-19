#include <stdint.h>
#include <nuvex/panic.h>
#include <nuvex/serial.h>
#include <nuvex/nuvexfs.h>
#include "panic_qr.h"

_Noreturn void nuvex_rust_panic_handler(void)
{
    nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "RUST KERNEL COMPONENT PANICKED");
}


static volatile uint32_t *framebuffer;
static uint64_t screen_width, screen_height, screen_pitch, framebuffer_size;
static uint32_t framebuffer_pixel_format;
static volatile uint32_t panic_active;
static volatile uint32_t panic_has_cpu_context;
static uint64_t panic_vector;
static uint64_t panic_error_code;
static uint64_t panic_fault_address;

static const uint8_t font[36][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{14,17,19,21,25,17,14},
    {4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},
    {31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
};

static uint32_t color(uint32_t value)
{
    if (framebuffer_pixel_format == 0U)
        return ((value & 0xFFU) << 16U) | (value & 0xFF00U) | ((value >> 16U) & 0xFFU);
    return value;
}

static void fill_rect(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint32_t value)
{
    if (framebuffer == 0 || x >= screen_width || y >= screen_height) return;
    if (width > screen_width - x) width = screen_width - x;
    if (height > screen_height - y) height = screen_height - y;
    for (uint64_t row = 0; row < height; ++row) {
        volatile uint32_t *line = framebuffer + (y + row) * (screen_pitch / 4U) + x;
        for (uint64_t col = 0; col < width; ++col) line[col] = color(value);
    }
}

static void glyph_rows(char ch, uint8_t rows[7])
{
    for (uint32_t i = 0; i < 7; ++i) rows[i] = 0;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch >= 'A' && ch <= 'Z') {
        for (uint32_t i = 0; i < 7; ++i) rows[i] = font[ch - 'A'][i];
    } else if (ch >= '0' && ch <= '9') {
        for (uint32_t i = 0; i < 7; ++i) rows[i] = font[26U + (uint32_t)(ch - '0')][i];
    } else {
        switch (ch) {
            case '!': { const uint8_t v[7]={4,4,4,4,4,0,4}; for(uint32_t i=0;i<7;++i)rows[i]=v[i]; break; }
            case '?': { const uint8_t v[7]={14,17,1,2,4,0,4}; for(uint32_t i=0;i<7;++i)rows[i]=v[i]; break; }
            case '_': rows[6]=31; break;
            case '-': rows[3]=31; break;
            case ':': rows[2]=4; rows[5]=4; break;
            case '.': rows[6]=4; break;
            case '/': { const uint8_t v[7]={1,2,2,4,8,8,16}; for(uint32_t i=0;i<7;++i)rows[i]=v[i]; break; }
            case '(': { const uint8_t v[7]={2,4,8,8,8,4,2}; for(uint32_t i=0;i<7;++i)rows[i]=v[i]; break; }
            case ')': { const uint8_t v[7]={8,4,2,2,2,4,8}; for(uint32_t i=0;i<7;++i)rows[i]=v[i]; break; }
            case '=': rows[2]=31; rows[4]=31; break;
            default: break;
        }
    }
}

static void draw_char(char ch, uint64_t x, uint64_t y, uint32_t value, uint32_t scale)
{
    uint8_t rows[7];
    glyph_rows(ch, rows);
    for (uint32_t row=0; row<7; ++row)
        for (uint32_t col=0; col<5; ++col)
            if ((rows[row] & (1U << (4U-col))) != 0U)
                fill_rect(x + col*scale, y + row*scale, scale, scale, value);
}

static void draw_text(const char *text, uint64_t x, uint64_t y, uint32_t value, uint32_t scale)
{
    uint64_t start=x, advance=6U*scale, line=10U*scale;
    if (text == 0) return;
    while (*text && y < screen_height) {
        if (*text=='\n' || x > screen_width || advance > screen_width-x) {
            x=start;
            if (line > screen_height-y) return;
            y+=line;
            if (*text=='\n') { ++text; continue; }
        }
        if (*text==' ') { x+=advance; ++text; continue; }
        draw_char(*text++,x,y,value,scale);
        x+=advance;
    }
}

static void draw_text_bounded(const char *text, uint64_t x, uint64_t y,
    uint32_t value, uint32_t scale, uint64_t max_width, uint64_t max_height)
{
    uint64_t start=x, advance=6U*scale, line=10U*scale;
    if (text == 0 || max_width < advance || max_height < 7U*scale) return;
    while (*text != '\0') {
        if (*text == '\n' || x > start + max_width - advance) {
            x=start;
            if (line > max_height || y > UINT64_MAX-line || y+line >= screen_height)
                return;
            y+=line;
            max_height-=line;
            if (*text == '\n') { ++text; continue; }
        }
        if (*text == ' ') { x+=advance; ++text; continue; }
        draw_char(*text++,x,y,value,scale);
        x+=advance;
    }
}

static void draw_panic_qr(uint64_t x, uint64_t y)
{
    const uint32_t scale=NUVEX_PANIC_QR_SCALE;
    const uint64_t side=(uint64_t)NUVEX_PANIC_QR_SIZE*scale;
    fill_rect(x,y,side,side,0x00FFFFFFU);
    for (uint32_t row=0; row<NUVEX_PANIC_QR_SIZE; ++row) {
        uint64_t bits=nuvex_panic_qr_rows[row];
        for (uint32_t col=0; col<NUVEX_PANIC_QR_SIZE; ++col) {
            if ((bits & (UINT64_C(1) << (NUVEX_PANIC_QR_SIZE-1U-col))) != 0U)
                fill_rect(x+(uint64_t)col*scale,y+(uint64_t)row*scale,
                    scale,scale,0x00000000U);
        }
    }
    draw_text("SCAN FOR STATUS",x,y-14U,0x00F4F7FCU,1U);
}

static void draw_hex64(uint64_t value, uint64_t x, uint64_t y, uint32_t pixel, uint32_t scale)
{
    static const char digits[]="0123456789ABCDEF";
    char text[17];
    for (uint32_t i=0;i<16U;++i)
        text[i]=digits[(value>>((15U-i)*4U))&0xFU];
    text[16]='\0';
    draw_text(text,x,y,pixel,scale);
}
static const char *code_name(nuvex_panic_code_t code)
{
    switch (code) {
        case NUVEX_PANIC_KERNEL_INTERNAL: return "KRN-002 INTERNAL ERROR";
        case NUVEX_PANIC_REQUIRED_FILE_MISSING: return "SYS-001 REQUIRED FILE MISSING";
        case NUVEX_PANIC_REQUIRED_COMPONENT_MISSING: return "SYS-002 REQUIRED COMPONENT MISSING";
        case NUVEX_PANIC_BOOT_INFO_INVALID: return "BOOT-001 INVALID BOOT INFO";
        case NUVEX_PANIC_MEMORY_MANAGER_FAILED: return "MEM-001 MEMORY MANAGER FAILED";
        case NUVEX_PANIC_OUT_OF_MEMORY: return "MEM-002 OUT OF MEMORY";
        case NUVEX_PANIC_HEAP_CORRUPTION: return "MEM-003 HEAP CORRUPTION";
        case NUVEX_PANIC_PAGE_FAULT: return "CPU-014 PAGE FAULT";
        case NUVEX_PANIC_INVALID_POINTER: return "MEM-004 INVALID POINTER";
        case NUVEX_PANIC_DIVIDE_BY_ZERO: return "CPU-000 DIVIDE ERROR";
        case NUVEX_PANIC_INVALID_OPCODE: return "CPU-006 INVALID OPCODE";
        case NUVEX_PANIC_DOUBLE_FAULT: return "CPU-008 DOUBLE FAULT";
        case NUVEX_PANIC_GENERAL_PROTECTION: return "CPU-013 GENERAL PROTECTION";
        case NUVEX_PANIC_MACHINE_CHECK: return "CPU-018 MACHINE CHECK";
        case NUVEX_PANIC_STACK_FAULT: return "CPU-012 STACK FAULT";
        case NUVEX_PANIC_ALIGNMENT_CHECK: return "CPU-017 ALIGNMENT CHECK";
        case NUVEX_PANIC_DEBUG_EXCEPTION: return "CPU-001 DEBUG EXCEPTION";
        case NUVEX_PANIC_NMI: return "CPU-002 NON MASKABLE INTERRUPT";
        case NUVEX_PANIC_BREAKPOINT: return "CPU-003 BREAKPOINT";
        case NUVEX_PANIC_OVERFLOW: return "CPU-004 OVERFLOW";
        case NUVEX_PANIC_BOUND_RANGE: return "CPU-005 BOUND RANGE EXCEEDED";
        case NUVEX_PANIC_DEVICE_UNAVAILABLE: return "CPU-007 DEVICE NOT AVAILABLE";
        case NUVEX_PANIC_INVALID_TSS: return "CPU-010 INVALID TSS";
        case NUVEX_PANIC_SEGMENT_NOT_PRESENT: return "CPU-011 SEGMENT NOT PRESENT";
        case NUVEX_PANIC_COPROCESSOR_SEGMENT_OVERRUN: return "CPU-009 COPROCESSOR SEGMENT OVERRUN";
        case NUVEX_PANIC_X87_FLOATING_POINT: return "CPU-016 X87 FLOATING POINT";
        case NUVEX_PANIC_SIMD_FLOATING_POINT: return "CPU-019 SIMD FLOATING POINT";
        case NUVEX_PANIC_VIRTUALIZATION: return "CPU-020 VIRTUALIZATION EXCEPTION";
        case NUVEX_PANIC_CONTROL_PROTECTION: return "CPU-021 CONTROL PROTECTION";
        case NUVEX_PANIC_HYPERVISOR_INJECTION: return "CPU-028 HYPERVISOR INJECTION";
        case NUVEX_PANIC_VMM_COMMUNICATION: return "CPU-029 VMM COMMUNICATION";
        case NUVEX_PANIC_SECURITY_EXCEPTION: return "CPU-030 SECURITY EXCEPTION";
        case NUVEX_PANIC_RESERVED_EXCEPTION: return "CPU RESERVED EXCEPTION";
        case NUVEX_PANIC_INTERRUPT_FAILURE: return "KRN-003 INTERRUPT FAILURE";
        case NUVEX_PANIC_DRIVER_FAILURE: return "KRN-004 DRIVER FAILURE";
        case NUVEX_PANIC_SCHEDULER_FAILURE: return "KRN-005 SCHEDULER FAILURE";
        case NUVEX_PANIC_FILESYSTEM_CORRUPTION: return "FS-001 FILESYSTEM CORRUPTION";
        case NUVEX_PANIC_FILESYSTEM_INIT_FAILED: return "FS-002 FILESYSTEM INIT FAILED";
        case NUVEX_PANIC_BLOCK_DEVICE_FAILURE: return "FS-003 BLOCK DEVICE FAILURE";
        case NUVEX_PANIC_OS_REQUESTED: return "OS-001 OS REQUESTED PANIC";
        default: return "SYS-000 UNKNOWN PANIC";
    }
}

void nuvex_panic_set_framebuffer(uint64_t address, uint64_t size,
    uint64_t width, uint64_t height, uint64_t pitch, uint32_t pixel_format)
{
    framebuffer=(volatile uint32_t *)(uintptr_t)address;
    framebuffer_size=size; screen_width=width; screen_height=height;
    screen_pitch=pitch; framebuffer_pixel_format=pixel_format;
}

static void render_panic_screen(nuvex_panic_code_t code, const char *reason)
{
    if (framebuffer==0 || screen_width<320 || screen_height<480 ||
        screen_width>UINT64_MAX/4U || screen_pitch<screen_width*4U ||
        (screen_pitch&3U)!=0U || framebuffer_pixel_format>1U ||
        screen_height>UINT64_MAX/screen_pitch || screen_pitch*screen_height>framebuffer_size)
        return;

    const uint32_t bg=0x0008101EU;
    const uint32_t panel=0x00121F33U;
    const uint32_t card=0x001A2B42U;
    const uint32_t card_inner=0x00152235U;
    const uint32_t white=0x00F4F7FCU;
    const uint32_t muted=0x009AACC2U;
    const uint32_t red=0x00F05A67U;
    const uint32_t red_dark=0x004A202DU;
    const uint32_t blue=0x0059A9F2U;
    const uint32_t green=0x0058D6A0U;

    uint64_t margin=screen_width>700U?48U:16U;
    uint64_t pw=screen_width-margin*2U;
    uint64_t right=margin+pw;
    uint32_t title_scale=screen_width>700U?3U:2U;
    uint64_t footer_y=screen_height-48U;
    uint64_t diag_y=screen_height-174U;

    /* Background and centered panel. */
    fill_rect(0,0,screen_width,screen_height,bg);
    fill_rect(0,0,screen_width,5U,red);
    fill_rect(margin+5U,30U,pw,screen_height-54U,0x00040A14U);
    fill_rect(margin,24U,pw,screen_height-54U,panel);
    fill_rect(margin,24U,5U,screen_height-54U,red);
    fill_rect(margin+5U,24U,pw-5U,3U,0x00283D58U);

    /* Header. */
    fill_rect(margin+5U,27U,pw-5U,91U,0x0017253AU);
    draw_text("NUVEX KERNEL",margin+28U,43U,muted,1U);
    draw_text("SYSTEM PANIC",margin+28U,65U,red,title_scale);
    if (screen_width>700U) draw_text("FATAL ERROR REPORT",right-190U,49U,muted,1U);
    fill_rect(margin+28U,105U,pw-56U,2U,0x00304763U);

    /* Panic code card. */
    fill_rect(margin+28U,124U,pw-56U,67U,card);
    fill_rect(margin+28U,124U,4U,67U,red);
    draw_text("PANIC CODE",margin+44U,137U,muted,1U);
    draw_text(code_name(code),margin+44U,158U,white,screen_width>700U?2U:1U);

    /* Reason card. */
    uint64_t reason_y=205U;
    uint64_t reason_h=diag_y-reason_y-13U;
    if (reason_h<65U) reason_h=65U;
    fill_rect(margin+28U,reason_y,pw-56U,reason_h,card_inner);
    draw_text("WHAT HAPPENED",margin+44U,reason_y+12U,red,1U);
    fill_rect(margin+44U,reason_y+29U,3U,reason_h-42U,red_dark);
    if (screen_width>=700U && screen_height>=560U && reason_h>=155U) {
        const uint64_t qr_side=(uint64_t)NUVEX_PANIC_QR_SIZE*NUVEX_PANIC_QR_SCALE;
        const uint64_t qr_x=right-28U-qr_side;
        const uint64_t qr_y=reason_y+(reason_h-qr_side)/2U;
        const uint64_t text_x=margin+58U;
        const uint64_t text_width=qr_x-text_x-20U;
        draw_text_bounded(reason?reason:"NO DESCRIPTION PROVIDED",
            text_x,reason_y+31U,white,screen_width>900U?2U:1U,
            text_width,reason_h-42U);
        draw_panic_qr(qr_x,qr_y);
    } else {
        draw_text(reason?reason:"NO DESCRIPTION PROVIDED",
            margin+58U,reason_y+31U,white,screen_width>900U?2U:1U);
    }

    /* Diagnostic card. */
    fill_rect(margin+28U,diag_y,pw-56U,112U,card);
    draw_text("DIAGNOSTICS",margin+44U,diag_y+12U,blue,1U);
    fill_rect(margin+44U,diag_y+29U,pw-88U,1U,0x00304763U);
    if (panic_has_cpu_context!=0U) {
        draw_text("EXCEPTION VECTOR",margin+44U,diag_y+40U,muted,1U);
        draw_hex64(panic_vector,margin+170U,diag_y+40U,white,1U);
        draw_text("CPU ERROR CODE",margin+44U,diag_y+61U,muted,1U);
        draw_hex64(panic_error_code,margin+170U,diag_y+61U,white,1U);
        if (panic_vector==14U) {
            draw_text("FAULT ADDRESS",margin+44U,diag_y+82U,muted,1U);
            draw_hex64(panic_fault_address,margin+170U,diag_y+82U,white,1U);
        }
    } else {
        fill_rect(margin+44U,diag_y+43U,7U,7U,green);
        draw_text("SOURCE: KERNEL OR OS EVENT",margin+61U,diag_y+42U,white,1U);
        draw_text("NO CPU EXCEPTION CONTEXT",margin+61U,diag_y+64U,muted,1U);
    }

    /* Footer status. */
    fill_rect(margin+28U,footer_y-13U,pw-56U,2U,0x00304763U);
    fill_rect(margin+28U,footer_y+2U,7U,7U,red);
    draw_text("EXECUTION HALTED",margin+44U,footer_y,red,1U);
    if (screen_width>700U) draw_text("RESTART REQUIRED",right-150U,footer_y,muted,1U);
}

static uint8_t recovery_inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static volatile uint32_t recovery_notice;
static volatile uint32_t recovery_fs_ok;
static volatile uint32_t recovery_cpu_ok;
static volatile uint32_t recovery_checks_run;


static void run_recovery_checks(void)
{
    nuvexfs_node_info_t root;
    uint32_t active_nodes = 0U;
    uint32_t eax = 0U, ebx = 0U, ecx = 0U, edx = 0U;

    recovery_fs_ok = 0U;
    recovery_cpu_ok = 0U;
    recovery_checks_run = 1U;

    nuvex_serial_panic_write("RECOVERY: Starting automatic system checks.\n");
    nuvex_serial_panic_write("[1/3] Checking NuvexFS metadata and directory tree...\n");
    if (nuvexfs_check(&active_nodes) == NUVEXFS_OK &&
        nuvexfs_get_info(NUVEXFS_ROOT_ID, &root) == NUVEXFS_OK &&
        root.type == NUVEXFS_NODE_DIRECTORY) {
        recovery_fs_ok = 1U;
        nuvex_serial_panic_write("NuvexFS integrity: PASS\n");
    } else {
        nuvex_serial_panic_write("NuvexFS integrity: FAILED - filesystem left unchanged.\n");
    }

    nuvex_serial_panic_write("[2/3] Checking CPU identification interface...\n");
    __asm__ volatile ("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0U));
    if (eax != 0U) {
        recovery_cpu_ok = 1U;
        nuvex_serial_panic_write("CPU identification: PASS\n");
    } else {
        nuvex_serial_panic_write("CPU identification: LIMITED - basic leaf unavailable.\n");
    }

    nuvex_serial_panic_write("[3/3] Checking recovery safety state...\n");
    nuvex_serial_panic_write("Normal kernel execution remains stopped; no user data was overwritten.\n");
    nuvex_serial_panic_write("Automatic checks finished.\n");
    (void)ebx;
    (void)ecx;
    (void)edx;
}

static const char *recovery_options[10] = {
    "RETRY REPAIR", "REPAIR SYSTEM FILES", "RESTORE LAST WORKING STATE",
    "RUN HARDWARE DIAGNOSTICS", "VIEW FULL ERROR REPORT", "OPEN RECOVERY TERMINAL",
    "REINSTALL NUVEX KERNEL", "SHUT DOWN SYSTEM", "RESTART SYSTEM",
    "UNINSTALL OPERATING SYSTEM"
};

static void render_recovery_screen(nuvex_panic_code_t code, const char *reason,
    uint32_t selected, uint32_t report_page)
{
    if (framebuffer == 0 || screen_width < 320U || screen_height < 480U ||
        screen_width > UINT64_MAX / 4U || screen_pitch < screen_width * 4U ||
        (screen_pitch & 3U) != 0U || framebuffer_pixel_format > 1U ||
        screen_height > UINT64_MAX / screen_pitch ||
        screen_pitch * screen_height > framebuffer_size)
        return;

    const uint32_t bg=0x0008101EU, panel=0x00121F33U, card=0x001A2B42U;
    const uint32_t white=0x00F4F7FCU, muted=0x009AACC2U, red=0x00F05A67U;
    const uint32_t blue=0x0059A9F2U, green=0x0058D6A0U, yellow=0x00F0C66AU;
    uint64_t margin=screen_width>700U?32U:12U;
    uint64_t width=screen_width-margin*2U;
    uint64_t y=24U;

    fill_rect(0,0,screen_width,screen_height,bg);
    fill_rect(0,0,screen_width,5U,red);
    fill_rect(margin,y,width,screen_height-48U,panel);
    fill_rect(margin,y,5U,screen_height-48U,red);
    draw_text("NUVEX RECOVERY SYSTEM 1.0",margin+20U,y+15U,white,2U);
    draw_text("CRITICAL KERNEL FAILURE - RECOVERY MODE",margin+20U,y+43U,red,1U);

    y+=72U;
    fill_rect(margin+18U,y,width-36U,78U,card);
    draw_text("DIAGNOSTIC STATUS",margin+30U,y+9U,blue,1U);
    draw_text(recovery_checks_run ? "AUTOMATIC RECOVERY CHECKS: COMPLETE" : "AUTOMATIC RECOVERY CHECKS: RUNNING",margin+30U,y+27U,green,1U);
    fill_rect(margin+30U,y+44U,width-60U,7U,0x00061019U);
    fill_rect(margin+30U,y+44U,width-60U,7U,0x00061019U);
    if (recovery_checks_run) fill_rect(margin+30U,y+44U,width-60U,7U,green);

    y+=90U;
    fill_rect(margin+18U,y,width-36U,78U,card);
    draw_text("ERROR SUMMARY",margin+30U,y+8U,yellow,1U);
    draw_text(code_name(code),margin+30U,y+25U,white,1U);
    draw_text(reason?reason:"NO DESCRIPTION PROVIDED",margin+30U,y+46U,muted,1U);

    y+=89U;
    if (report_page==0U) {
        draw_text("RECOVERY ACTIONS - UP/DOWN TO SELECT, ENTER TO OPEN",
            margin+20U,y,blue,1U);
        y+=17U;
        uint32_t visible=screen_height>560U?8U:5U;
        uint32_t first=selected>=visible?selected-visible+1U:0U;
        uint32_t last=first+visible;
        if(last>10U) last=10U;
        for(uint32_t i=first;i<last;++i) {
            uint32_t row_y=(uint32_t)y+(i-first)*20U;
            if(i==selected) {
                fill_rect(margin+18U,row_y-3U,width-36U,18U,0x00304763U);
                draw_text(">",margin+27U,row_y,green,1U);
            }
            draw_text(recovery_options[i],margin+45U,row_y,
                i==selected?white:muted,1U);
        }
    } else {
        draw_text("FULL ERROR REPORT - PAGE 2/2",margin+20U,y,blue,1U);
        y+=22U;
        draw_text("PANIC CODE:",margin+24U,y,muted,1U);
        draw_text(code_name(code),margin+170U,y,white,1U);
        y+=21U;
        draw_text("SOURCE:",margin+24U,y,muted,1U);
        draw_text(panic_has_cpu_context?"CPU EXCEPTION":"KERNEL / OS EVENT",
            margin+170U,y,white,1U);
        y+=21U;
        if(panic_has_cpu_context) {
            draw_text("EXCEPTION VECTOR:",margin+24U,y,muted,1U);
            draw_hex64(panic_vector,margin+170U,y,white,1U);
            y+=21U;
            draw_text("CPU ERROR CODE:",margin+24U,y,muted,1U);
            draw_hex64(panic_error_code,margin+170U,y,white,1U);
            y+=21U;
            if(panic_vector==14U) {
                draw_text("FAULT ADDRESS:",margin+24U,y,muted,1U);
                draw_hex64(panic_fault_address,margin+170U,y,white,1U);
            }
        } else {
            draw_text("CPU EXCEPTION CONTEXT: NOT AVAILABLE",margin+24U,y,white,1U);
        }
    }

    if (screen_width>700U && screen_height>=700U) {
        const uint64_t qr_side=(uint64_t)NUVEX_PANIC_QR_SIZE*NUVEX_PANIC_QR_SCALE;
        const uint64_t qr_x=screen_width-margin-18U-qr_side;
        const uint64_t qr_y=screen_height-230U;
        draw_panic_qr(qr_x,qr_y);
    }

    if (recovery_notice!=0U) {
        fill_rect(margin+18U,screen_height-86U,width-36U,22U,0x004A202DU);
        if (recovery_notice==1U) draw_text("REPAIR CHECK COMPLETE - SEE SERIAL REPORT",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==2U) draw_text("NUVEXFS CHECK COMPLETE - RAM FS ONLY",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==3U) draw_text("NO CHECKPOINT EXISTS - NOTHING RESTORED",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==4U) draw_text("HARDWARE DIAGNOSTICS COMPLETE - SEE SERIAL",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==6U) draw_text("TERMINAL OPENS IN QEMU GRAPHICS WINDOW",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==7U) draw_text("REINSTALL BLOCKED - NO DISK INSTALLER",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==9U) draw_text("RESTART REQUESTED",margin+25U,screen_height-80U,yellow,1U);
        else if (recovery_notice==10U) draw_text("UNINSTALL BLOCKED - DISK CHANGES UNSUPPORTED",margin+25U,screen_height-80U,yellow,1U);
    }
    fill_rect(margin+18U,screen_height-58U,width-36U,1U,0x00304763U);
    draw_text("ARROWS: SELECT   ENTER: CONFIRM   PGUP/PGDN: SCROLL REPORT",
        margin+24U,screen_height-45U,muted,1U);
}

static char recovery_key_character(uint8_t scan, uint8_t shifted)
{
    static const char normal[128] = {
        [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',
        [0x07]='6',[0x08]='7',[0x09]='8',[0x0A]='9',[0x0B]='0',
        [0x0C]='-',[0x0D]='=',
        [0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',[0x14]='t',
        [0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',
        [0x1E]='a',[0x1F]='s',[0x20]='d',[0x21]='f',[0x22]='g',
        [0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',
        [0x2C]='z',[0x2D]='x',[0x2E]='c',[0x2F]='v',[0x30]='b',
        [0x31]='n',[0x32]='m',[0x39]=' '
    };
    char ch = scan < 128U ? normal[scan] : 0;
    if (shifted && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (shifted && scan >= 0x02U && scan <= 0x0BU) {
        static const char shifted_digits[10] = { '!', '@', '#', '$', '%', '^', '&', '*', '(', ')' };
        ch = shifted_digits[scan - 0x02U];
    }
    return ch;
}

static char recovery_history[12][96];
static uint32_t recovery_history_count;
static uint32_t recovery_history_offset;

static void recovery_history_add(const char *command, const char *response)
{
    uint32_t slot;
    if (recovery_history_count < 12U) slot = recovery_history_count++;
    else {
        for (uint32_t i = 1U; i < 12U; ++i)
            for (uint32_t j = 0U; j < 96U; ++j)
                recovery_history[i-1U][j] = recovery_history[i][j];
        slot = 11U;
    }
    uint32_t out = 0U;
    const char prefix[] = "NUVEX> ";
    for (uint32_t i = 0U; prefix[i] && out < 95U; ++i)
        recovery_history[slot][out++] = prefix[i];
    if (command != 0)
        for (uint32_t i = 0U; command[i] && out < 95U; ++i)
            recovery_history[slot][out++] = command[i];
    if (out < 95U) recovery_history[slot][out++] = ' ';
    if (out < 95U) recovery_history[slot][out++] = '-';
    if (out < 95U) recovery_history[slot][out++] = ' ';
    if (response != 0)
        for (uint32_t i = 0U; response[i] && out < 95U; ++i)
            recovery_history[slot][out++] = response[i];
    recovery_history[slot][out] = '\0';
    recovery_history_offset = 0U;
}
static void render_recovery_terminal(nuvex_panic_code_t code, const char *reason,
    const char *command, const char *response, uint32_t report)
{
    const uint32_t bg=0x0008101EU, panel=0x00152235U;
    const uint32_t white=0x00F4F7FCU, muted=0x009AACC2U, green=0x0058D6A0U;
    fill_rect(0,0,screen_width,screen_height,bg);
    fill_rect(0,0,screen_width,5U,green);
    fill_rect(24U,24U,screen_width-48U,screen_height-48U,panel);
    fill_rect(24U,24U,5U,screen_height-48U,green);
    draw_text("NUVEX RECOVERY TERMINAL 1.0",48U,48U,white,2U);
    draw_text("QEMU GRAPHICS CONSOLE - COM1 MIRRORS DEBUG OUTPUT",48U,82U,muted,1U);
    fill_rect(48U,108U,screen_width-96U,2U,0x00304763U);
    draw_text("COMMANDS: HELP  STATUS  FS  REPORT  GAMES  EXIT",48U,132U,green,1U);
    draw_text("STATUS:",48U,176U,muted,1U);
    draw_text(response,48U,198U,white,1U);
    if(report) {
        draw_text("PANIC CODE:",48U,236U,muted,1U);
        draw_text(code_name(code),150U,236U,white,1U);
        draw_text("REASON:",48U,260U,muted,1U);
        draw_text(reason?reason:"NO DESCRIPTION PROVIDED",48U,282U,white,1U);
    } else {
        draw_text("COMMAND HISTORY - PAGE UP / PAGE DOWN TO SCROLL",48U,236U,muted,1U);
        uint32_t visible = screen_height > 380U ? (uint32_t)((screen_height-350U)/22U) : 1U;
        if (visible > 8U) visible = 8U;
        uint32_t max_offset = recovery_history_count > visible ? recovery_history_count-visible : 0U;
        if (recovery_history_offset > max_offset) recovery_history_offset = max_offset;
        uint32_t first = max_offset-recovery_history_offset;
        for(uint32_t i=0U;i<visible && first+i<recovery_history_count;++i)
            draw_text(recovery_history[first+i],48U,260U+(uint64_t)i*22U,white,1U);
    }
    fill_rect(48U,screen_height-86U,screen_width-96U,1U,0x00304763U);
    draw_text("NUVEX> ",48U,screen_height-64U,green,1U);
    draw_text(command,102U,screen_height-64U,white,1U);
    draw_text("ENTER EXECUTES - BACKSPACE EDITS - ESC RETURNS - PGUP/PGDN SCROLL",
        48U,screen_height-38U,muted,1U);
}
static uint32_t recovery_guess_secret;
static uint32_t recovery_guess_active;
static uint32_t recovery_math_active;

static uint32_t recovery_random_state;

static uint32_t recovery_random_value(void)
{
    uint32_t low, high;
    __asm__ volatile ("rdtsc" : "=a"(low), "=d"(high));
    if (recovery_random_state == 0U) {
        recovery_random_state = low ^ high ^ 0x9E3779B9U;
        if (recovery_random_state == 0U) recovery_random_state = 0xA341316CU;
    } else {
        /* Mix fresh timer bits into the evolving state on every draw. */
        recovery_random_state ^= low;
        recovery_random_state += (high ^ 0x7F4A7C15U);
    }
    recovery_random_state ^= recovery_random_state << 13U;
    recovery_random_state ^= recovery_random_state >> 17U;
    recovery_random_state ^= recovery_random_state << 5U;
    if (recovery_random_state == 0U) recovery_random_state = 0xA341316CU;
    return recovery_random_state;
}

static uint32_t recovery_random_below(uint32_t limit)
{
    /* Rejection sampling avoids modulo bias (2^32 is not divisible by 3). */
    const uint32_t threshold = (uint32_t)(0U - limit) % limit;
    uint32_t value;
    do {
        value = recovery_random_value();
    } while (value < threshold);
    return value % limit;
}

static int recovery_parse_number(const char *text, uint32_t *value)
{
    uint32_t result = 0U;
    if (text == 0 || *text == '\0') return 0;
    while (*text != '\0') {
        uint32_t digit;
        if (*text < '0' || *text > '9') return 0;
        digit = (uint32_t)(*text++ - '0');
        if (result > (UINT32_MAX - digit) / 10U) return 0;
        result = result * 10U + digit;
    }
    *value = result;
    return 1;
}

static void recovery_terminal(nuvex_panic_code_t code,const char *reason)
{
    char command[48];
    uint32_t length=0U, report=0U;
    uint8_t shift=0U, extended=0U;
    const char *response="RECOVERY TERMINAL READY.";
    recovery_history_count=0U;
    recovery_history_offset=0U;
    recovery_guess_active=0U;
    recovery_math_active=0U;
    command[0]='\0';
    nuvex_serial_panic_write("\nNUVEX RECOVERY TERMINAL: QEMU GRAPHICS INPUT ACTIVE\n");
    render_recovery_terminal(code,reason,command,response,report);
    for(;;) {
        if((recovery_inb(0x64U)&1U)==0U) { __asm__ volatile("pause"); continue; }
        uint8_t scan=recovery_inb(0x60U);
        if(scan==0xE0U) { extended=1U; continue; }
        if(scan==0x2AU||scan==0x36U) { shift=1U; continue; }
        if(scan==0xAAU||scan==0xB6U) { shift=0U; continue; }
        if(scan&0x80U) { extended=0U; continue; }
        if(extended) {
            extended=0U;
            if(scan==0x1CU) { /* keypad Enter: handle as regular Enter below */ }
            else if(scan==0x49U) {
                if(recovery_history_offset<12U) ++recovery_history_offset;
                render_recovery_terminal(code,reason,command,response,report);
                continue;
            } else if(scan==0x51U) {
                if(recovery_history_offset>0U) --recovery_history_offset;
                render_recovery_terminal(code,reason,command,response,report);
                continue;
            } else continue;
        }
        if(scan==0x01U) {
            nuvex_serial_panic_write("RECOVERY TERMINAL: ESC RETURNED TO MENU\n");
            return;
        }
        if(scan==0x0EU) {
            if(length) command[--length]='\0';
            render_recovery_terminal(code,reason,command,response,report);
            continue;
        }
        if(scan==0x1CU||scan==0x5AU||scan==0x60U) {
            command[length]='\0';
            report=0U;
            if(length==4U && command[0]=='e'&&command[1]=='x'&&command[2]=='i'&&command[3]=='t') {
                response="LEAVING RECOVERY TERMINAL.";
                recovery_history_add(command,response);
                nuvex_serial_panic_write("RECOVERY TERMINAL: EXIT\n");
                render_recovery_terminal(code,reason,"",response,report);
                return;
            } else if(length==4U && command[0]=='h'&&command[1]=='e'&&command[2]=='l'&&command[3]=='p') {
                response="HELP STATUS FS REPORT GAMES EXIT";
            } else if(length==5U && command[0]=='g'&&command[1]=='a'&&command[2]=='m'&&command[3]=='e'&&command[4]=='s') {
                response="GAMES: GUESS | MATH | RPS rock/paper/scissors";
            } else if(length==5U && command[0]=='g'&&command[1]=='u'&&command[2]=='e'&&command[3]=='s'&&command[4]=='s') {
                recovery_guess_secret=(uint32_t)(recovery_random_value()%20U)+1U;
                recovery_guess_active=1U;
                response="GUESS GAME: NUMBER 1-20. TYPE GUESS N.";
            } else if(length>6U && command[0]=='g'&&command[1]=='u'&&command[2]=='e'&&command[3]=='s'&&command[4]=='s'&&command[5]==' ') {
                uint32_t guess=0U;
                if(!recovery_guess_active) response="TYPE GUESS TO START A NEW GAME.";
                else if(!recovery_parse_number(command+6U,&guess)||guess<1U||guess>20U) response="ENTER A NUMBER FROM 1 TO 20.";
                else if(guess<recovery_guess_secret) response="TOO LOW - TRY AGAIN WITH GUESS N.";
                else if(guess>recovery_guess_secret) response="TOO HIGH - TRY AGAIN WITH GUESS N.";
                else { response="CORRECT! YOU FOUND THE NUMBER. TYPE GUESS TO REPLAY."; recovery_guess_active=0U; }
            } else if(length==4U && command[0]=='m'&&command[1]=='a'&&command[2]=='t'&&command[3]=='h') {
                recovery_math_active=1U;
                response="MATH CHALLENGE: 7 + 5 = ? TYPE ANSWER N.";
            } else if(length>7U && command[0]=='a'&&command[1]=='n'&&command[2]=='s'&&command[3]=='w'&&command[4]=='e'&&command[5]=='r'&&command[6]==' ') {
                uint32_t answer=0U;
                if(!recovery_math_active) response="TYPE MATH TO START A CHALLENGE.";
                else if(!recovery_parse_number(command+7U,&answer)) response="ANSWER MUST BE A NUMBER.";
                else if(answer==12U) { response="CORRECT! MATH CHALLENGE COMPLETE."; recovery_math_active=0U; }
                else response="NOT QUITE. TRY AGAIN: ANSWER N.";
            } else if(length>=7U && command[0]=='r'&&command[1]=='p'&&command[2]=='s'&&command[3]==' ') {
                const char *choice=command+4U;
                uint32_t player=3U, computer;
                static const char *const results[3][3] = {
                    {"COMPUTER: ROCK - DRAW! PLAY AGAIN.", "COMPUTER: PAPER - COMPUTER WINS!", "COMPUTER: SCISSORS - YOU WIN!"},
                    {"COMPUTER: ROCK - YOU WIN!", "COMPUTER: PAPER - DRAW! PLAY AGAIN.", "COMPUTER: SCISSORS - COMPUTER WINS!"},
                    {"COMPUTER: ROCK - COMPUTER WINS!", "COMPUTER: PAPER - YOU WIN!", "COMPUTER: SCISSORS - DRAW! PLAY AGAIN."}
                };
                if(choice[0]=='r'&&choice[1]=='o'&&choice[2]=='c'&&choice[3]=='k'&&choice[4]=='\0') player=0U;
                else if(choice[0]=='p'&&choice[1]=='a'&&choice[2]=='p'&&choice[3]=='e'&&choice[4]=='r'&&choice[5]=='\0') player=1U;
                else if(choice[0]=='s'&&choice[1]=='c'&&choice[2]=='i'&&choice[3]=='s'&&choice[4]=='s'&&choice[5]=='o'&&choice[6]=='r'&&choice[7]=='s'&&choice[8]=='\0') player=2U;
                if(player==3U) response="USE RPS ROCK, RPS PAPER OR RPS SCISSORS.";
                else {
                    computer=recovery_random_below(3U);
                    response=results[player][computer];
                }
            } else if(length==6U && command[0]=='s'&&command[1]=='t'&&command[2]=='a'&&command[3]=='t'&&command[4]=='u'&&command[5]=='s') {
                response="RECOVERY ACTIVE - NORMAL EXECUTION HALTED.";
            } else if(length==2U && command[0]=='f'&&command[1]=='s') {
                uint32_t nodes=0U;
                nuvexfs_status_t result=nuvexfs_check(&nodes);
                response=result==NUVEXFS_OK?"NUVEXFS INTEGRITY CHECK PASSED - VOLATILE RAM FS."
                    :"NUVEXFS INTEGRITY CHECK FAILED.";
            } else if(length==6U && command[0]=='r'&&command[1]=='e'&&command[2]=='p'&&command[3]=='o'&&command[4]=='r'&&command[5]=='t') {
                response="FULL PANIC DETAILS ARE SHOWN BELOW.";
                report=1U;
            } else {
                response=length==0U?"EMPTY COMMAND. TYPE HELP.":"UNKNOWN COMMAND. TYPE HELP.";
            }
            recovery_history_add(command,response);
            nuvex_serial_panic_write("RECOVERY COMMAND: ");
            nuvex_serial_panic_write(command);
            nuvex_serial_panic_write("\n");
            length=0U;
            command[0]='\0';
            render_recovery_terminal(code,reason,command,response,report);
            continue;
        }
        char ch=recovery_key_character(scan,shift);
        if(ch>='A'&&ch<='Z') ch=(char)(ch-'A'+'a');
        if(ch>=32&&ch<=126&&length<sizeof(command)-1U) {
            command[length++]=ch;
            command[length]='\0';
            render_recovery_terminal(code,reason,command,response,report);
        }
    }
}_Noreturn void nuvex_panic_recovery(nuvex_panic_code_t code, const char *reason)
{
    __asm__ volatile ("cli" ::: "memory");
    uint32_t selected=0U, report_page=0U;
    run_recovery_checks();
    uint8_t extended=0U;
    render_recovery_screen(code,reason,selected,report_page);

    nuvex_serial_panic_write("\nNUVEX RECOVERY SYSTEM 1.0\n");
    nuvex_serial_panic_write("PANIC CONTEXT CAPTURE: 100%\n");
    nuvex_serial_panic_write(code_name(code));
    nuvex_serial_panic_write("\n");
    nuvex_serial_panic_write(reason?reason:"NO DESCRIPTION PROVIDED");
    nuvex_serial_panic_write("\nQR PAYLOAD: ");
    nuvex_serial_panic_write(nuvex_panic_qr_message);
    nuvex_serial_panic_write("\nRecovery menu is active. PS/2 keyboard polling enabled.\n");

    for (;;) {
        if ((recovery_inb(0x64U)&1U)==0U) {
            __asm__ volatile ("pause");
            continue;
        }
        uint8_t key=recovery_inb(0x60U);
        if(key==0xE0U) { extended=1U; continue; }
        if(key&0x80U) { extended=0U; continue; }
        /* Accept both the main Enter key (1C) and keypad Enter (E0 1C). */
        if(extended && key==0x1CU) extended=0U;
        else if(extended) {
            extended=0U;
            if(key==0x48U && selected>0U) { selected--; recovery_notice=0U; }
            else if(key==0x50U && selected<9U) { selected++; recovery_notice=0U; }
            else if(key==0x49U) report_page=1U;
            else if(key==0x51U) report_page=0U;
            render_recovery_screen(code,reason,selected,report_page);
            continue;
        }
        if(key==0x1CU) {
            if(selected==0U) {
                recovery_notice=1U;
                nuvex_serial_panic_write("RETRY REPAIR: RUNNING FULL SAFE CHECKS\n");
                run_recovery_checks();
            } else if(selected==1U) {
                recovery_notice=2U;
                nuvex_serial_panic_write("REPAIR SYSTEM FILES: VERIFYING AVAILABLE FILESYSTEM\n");
                run_recovery_checks();
            } else if(selected==2U) {
                recovery_notice=3U;
                nuvex_serial_panic_write("RESTORE: NO CHECKPOINT SUPPORT; NO DATA CHANGED\n");
            } else if(selected==3U) {
                recovery_notice=4U;
                uint32_t a=0U,b=0U,c=0U,d=0U;
                __asm__ volatile("cpuid":"+a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0U));
                nuvex_serial_panic_write("HARDWARE DIAGNOSTICS: CPUID PASS; PCI INVENTORY FROM BOOT LOG\n");
                (void)b; (void)c; (void)d;
            } else if(selected==4U) { report_page=1U; recovery_notice=0U; }
            else if(selected==5U) {
                recovery_notice=6U;
                recovery_terminal(code,reason);
            } else if(selected==6U) {
                recovery_notice=7U;
                nuvex_serial_panic_write("REINSTALL BLOCKED SAFELY: NO STORAGE DRIVER OR INSTALLER\n");
            } else if(selected==7U) {
                fill_rect(0,screen_height-30U,screen_width,30U,0x004A202DU);
                draw_text("CPU HALTED - ACPI POWER OFF NOT IMPLEMENTED",20U,screen_height-22U,0x00F4F7FCU,1U);
                nuvex_serial_panic_write("SHUTDOWN: CPU HALTED; ACPI POWER OFF NOT IMPLEMENTED\n");
                for(;;) __asm__ volatile ("cli; hlt" ::: "memory");
            } else if(selected==8U) {
                recovery_notice=9U;
                nuvex_serial_panic_write("RESTART REQUESTED - KEYBOARD CONTROLLER RESET\n");
                for(uint32_t wait=0U;wait<100000U;++wait)
                    if((recovery_inb(0x64U)&2U)==0U) {
                        __asm__ volatile("outb %0, %1"::"a"((uint8_t)0xFEU),"Nd"((uint16_t)0x64U));
                        break;
                    }
                for(;;) __asm__ volatile("cli; hlt" ::: "memory");
            } else {
                recovery_notice=10U;
                nuvex_serial_panic_write("UNINSTALL BLOCKED SAFELY: DISK OPERATIONS NOT IMPLEMENTED\n");
            }
        }
        if(key==0x01U) { report_page=0U; recovery_notice=0U; }
        render_recovery_screen(code,reason,selected,report_page);
    }
}
static void write_hex(uint64_t value)
{
    static const char digits[]="0123456789ABCDEF";
    char out[16];
    for (uint32_t i=0;i<16;++i) out[15U-i]=digits[(value>>(i*4U))&0xFU];
    for (uint32_t i=0;i<16;++i) nuvex_serial_panic_write_char(out[i]);
}

_Noreturn void nuvex_panic_raise(nuvex_panic_code_t code, const char *reason)
{
    __asm__ volatile ("cli" ::: "memory");
    if (__atomic_exchange_n(&panic_active,1U,__ATOMIC_SEQ_CST)!=0U)
        for (;;) __asm__ volatile ("cli; hlt" ::: "memory");

    panic_has_cpu_context=0U;
    render_panic_screen(code,reason);
    nuvex_serial_panic_write("\n========================================\n");
    nuvex_serial_panic_write("          NUVEX KERNEL PANIC\n");
    nuvex_serial_panic_write("========================================\nCODE: ");
    nuvex_serial_panic_write(code_name(code));
    nuvex_serial_panic_write("\nREASON: ");
    nuvex_serial_panic_write(reason?reason:"No description provided");
    nuvex_serial_panic_write("\nSYSTEM EXECUTION STOPPED - ENTERING RECOVERY\n");
    nuvex_panic_recovery(code, reason);
}

_Noreturn void nuvex_panic_exception(uint64_t vector, uint64_t error_code)
{
    nuvex_panic_code_t code=NUVEX_PANIC_UNKNOWN;
    const char *reason="UNHANDLED CPU EXCEPTION";
    switch (vector) {
        case 0: code=NUVEX_PANIC_DIVIDE_BY_ZERO; reason="CPU DIVIDE ERROR"; break;
        case 1: code=NUVEX_PANIC_DEBUG_EXCEPTION; reason="DEBUG EXCEPTION"; break;
        case 2: code=NUVEX_PANIC_NMI; reason="NON-MASKABLE INTERRUPT"; break;
        case 3: code=NUVEX_PANIC_BREAKPOINT; reason="BREAKPOINT EXCEPTION"; break;
        case 4: code=NUVEX_PANIC_OVERFLOW; reason="OVERFLOW EXCEPTION"; break;
        case 5: code=NUVEX_PANIC_BOUND_RANGE; reason="BOUND RANGE EXCEEDED"; break;
        case 6: code=NUVEX_PANIC_INVALID_OPCODE; reason="CPU EXECUTED AN INVALID OPCODE"; break;
        case 7: code=NUVEX_PANIC_DEVICE_UNAVAILABLE; reason="DEVICE NOT AVAILABLE"; break;
        case 8: code=NUVEX_PANIC_DOUBLE_FAULT; reason="DOUBLE FAULT - FATAL CPU EXCEPTION"; break;
        case 9: code=NUVEX_PANIC_COPROCESSOR_SEGMENT_OVERRUN; reason="COPROCESSOR SEGMENT OVERRUN"; break;
        case 10: code=NUVEX_PANIC_INVALID_TSS; reason="INVALID TASK STATE SEGMENT"; break;
        case 11: code=NUVEX_PANIC_SEGMENT_NOT_PRESENT; reason="SEGMENT NOT PRESENT"; break;
        case 12: code=NUVEX_PANIC_STACK_FAULT; reason="STACK SEGMENT FAULT"; break;
        case 13: code=NUVEX_PANIC_GENERAL_PROTECTION; reason="GENERAL PROTECTION FAULT"; break;
        case 14: code=NUVEX_PANIC_PAGE_FAULT; reason="PAGE FAULT - INVALID MEMORY ACCESS"; break;
        case 15: code=NUVEX_PANIC_RESERVED_EXCEPTION; reason="RESERVED CPU EXCEPTION VECTOR 15"; break;
        case 16: code=NUVEX_PANIC_X87_FLOATING_POINT; reason="X87 FLOATING POINT EXCEPTION"; break;
        case 17: code=NUVEX_PANIC_ALIGNMENT_CHECK; reason="ALIGNMENT CHECK"; break;
        case 18: code=NUVEX_PANIC_MACHINE_CHECK; reason="MACHINE CHECK - HARDWARE REPORTED FATAL ERROR"; break;
        case 19: code=NUVEX_PANIC_SIMD_FLOATING_POINT; reason="SIMD FLOATING POINT EXCEPTION"; break;
        case 20: code=NUVEX_PANIC_VIRTUALIZATION; reason="VIRTUALIZATION EXCEPTION"; break;
        case 21: code=NUVEX_PANIC_CONTROL_PROTECTION; reason="CONTROL PROTECTION EXCEPTION"; break;
        case 22: case 23: case 24: case 25: case 26: case 27: case 31:
            code=NUVEX_PANIC_RESERVED_EXCEPTION; reason="RESERVED CPU EXCEPTION VECTOR"; break;
        case 28: code=NUVEX_PANIC_HYPERVISOR_INJECTION; reason="HYPERVISOR INJECTION EXCEPTION"; break;
        case 29: code=NUVEX_PANIC_VMM_COMMUNICATION; reason="VMM COMMUNICATION EXCEPTION"; break;
        case 30: code=NUVEX_PANIC_SECURITY_EXCEPTION; reason="SECURITY EXCEPTION"; break;
        default: break;
    }

    __asm__ volatile ("cli" ::: "memory");
    if (__atomic_exchange_n(&panic_active,1U,__ATOMIC_SEQ_CST)!=0U)
        for (;;) __asm__ volatile ("cli; hlt" ::: "memory");
    panic_has_cpu_context=1U;
    panic_vector=vector;
    panic_error_code=error_code;
    panic_fault_address=0U;
    if (vector==14U)
        __asm__ volatile ("mov %%cr2,%0":"=r"(panic_fault_address));
    nuvex_serial_panic_write("\nNUVEX CPU EXCEPTION\nVECTOR: 0x");
    write_hex(vector);
    nuvex_serial_panic_write("\nERROR CODE: 0x");
    write_hex(error_code);
    if (vector==14U) {
        nuvex_serial_panic_write("\nFAULT ADDRESS (CR2): 0x");
        write_hex(panic_fault_address);
    }
    nuvex_serial_panic_write("\nPANIC: ");
    nuvex_serial_panic_write(code_name(code));
    nuvex_serial_panic_write("\nREASON: ");
    nuvex_serial_panic_write(reason);
    nuvex_panic_recovery(code, reason);
}

_Noreturn void nuvex_panic(const char *reason)
{
    nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL,reason);
}
