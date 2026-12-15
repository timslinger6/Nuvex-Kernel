#include <stdint.h>
#include <nuvex/console.h>
#define BG 0x00101828U
#define PANEL 0x00192338U
#define TEXT 0x00E8EEF7U
#define ACCENT 0x004C91D8U
#define LINE 20U
#define SCALE 2U
static volatile uint32_t *fb;
static uint64_t sw,sh,pitch;
static uint32_t format,active;
static char history[8192];
static uint32_t history_head,history_count,view_offset;
static const uint8_t font[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
static uint32_t enc(uint32_t c){return format==0?((c&255U)<<16)|(c&0xFF00U)|((c>>16)&255U):c;}
static void fill(uint64_t x,uint64_t y,uint64_t w,uint64_t h,uint32_t c){
 if(!fb||x>=sw||y>=sh)return;
 if(w>sw-x)w=sw-x;
 if(h>sh-y)h=sh-y;
 uint32_t v=enc(c);
 for(uint64_t r=0;r<h;r++){volatile uint32_t *p=fb+(y+r)*pitch+x;for(uint64_t q=0;q<w;q++)p[q]=v;}
}
static void glyph(char ch,uint8_t rows[7]){
 for(uint32_t i=0;i<7;i++)rows[i]=0;
 if(ch>='a'&&ch<='z')ch=(char)(ch-'a'+'A');
 if(ch>='A'&&ch<='Z'){for(uint32_t i=0;i<7;i++)rows[i]=font[ch-'A'][i];}
 else if(ch>='0'&&ch<='9'){for(uint32_t i=0;i<7;i++)rows[i]=font[26+ch-'0'][i];}
 else switch(ch){
 case '!':rows[0]=4;rows[1]=4;rows[2]=4;rows[3]=4;rows[4]=4;rows[6]=4;break;
 case '?':rows[0]=14;rows[1]=17;rows[2]=1;rows[3]=2;rows[4]=4;rows[6]=4;break;
 case '.':rows[6]=4;break;case ',':rows[5]=4;rows[6]=8;break;case ':':rows[2]=4;rows[5]=4;break;
 case '-':rows[3]=31;break;case '_':rows[6]=31;break;case '=':rows[2]=31;rows[4]=31;break;
 case '+':rows[1]=4;rows[2]=4;rows[3]=31;rows[4]=4;rows[5]=4;break;
 case '/':rows[0]=1;rows[1]=2;rows[2]=2;rows[3]=4;rows[4]=8;rows[5]=8;rows[6]=16;break;
 case '(':rows[0]=2;rows[1]=4;rows[2]=8;rows[3]=8;rows[4]=8;rows[5]=4;rows[6]=2;break;
 case ')':rows[0]=8;rows[1]=4;rows[2]=2;rows[3]=2;rows[4]=2;rows[5]=4;rows[6]=8;break;
 case '[':rows[0]=14;rows[1]=8;rows[2]=8;rows[3]=8;rows[4]=8;rows[5]=8;rows[6]=14;break;
 case ']':rows[0]=14;rows[1]=2;rows[2]=2;rows[3]=2;rows[4]=2;rows[5]=2;rows[6]=14;break;
 case '>':rows[0]=16;rows[1]=8;rows[2]=4;rows[3]=2;rows[4]=4;rows[5]=8;rows[6]=16;break;
 case '<':rows[0]=1;rows[1]=2;rows[2]=4;rows[3]=8;rows[4]=4;rows[5]=2;rows[6]=1;break;
 case '*':rows[1]=21;rows[2]=14;rows[3]=31;rows[4]=14;rows[5]=21;break;

 default:break;
 }
}
static void draw(char ch,uint64_t x,uint64_t y){
 uint8_t rows[7];glyph(ch,rows);
 for(uint32_t r=0;r<7;r++)for(uint32_t c=0;c<5;c++)if(rows[r]&(1U<<(4U-c)))fill(x+c*SCALE,y+r*SCALE,SCALE,SCALE,TEXT);
}
static uint32_t console_columns(void)
{
    uint64_t columns = sw > 36U ? (sw - 36U) / 12U : 1U;
    return columns > 0xFFFFFFFFU ? 0xFFFFFFFFU : (uint32_t)columns;
}

static uint32_t console_visible_rows(void)
{
    uint64_t rows = sh > 52U ? (sh - 52U) / LINE : 1U;
    return rows > 0xFFFFFFFFU ? 0xFFFFFFFFU : (uint32_t)rows;
}

static char history_at(uint32_t index)
{
    return history[(history_head + index) % (uint32_t)sizeof(history)];
}

static void render_history(void)
{
    if (!active || !fb) return;
    uint32_t columns = console_columns();
    uint32_t visible = console_visible_rows();
    uint32_t total_lines = 1U, column = 0U;

    for (uint32_t i = 0; i < history_count; ++i) {
        char ch = history_at(i);
        if (ch == '\n') { ++total_lines; column = 0U; }
        else if (ch == '\r') { }
        else {
            if (column >= columns) { ++total_lines; column = 0U; }
            ++column;
        }
    }

    uint32_t max_offset = total_lines > visible ? total_lines - visible : 0U;
    if (view_offset > max_offset) view_offset = max_offset;
    uint32_t first_line = max_offset - view_offset;
    uint32_t line = 0U;
    column = 0U;
    fill(0,36,sw,sh-36U,BG);

    for (uint32_t i = 0; i < history_count; ++i) {
        char ch = history_at(i);
        if (ch == '\n') { ++line; column = 0U; continue; }
        if (ch == '\r') continue;
        if (column >= columns) { ++line; column = 0U; }
        if (line >= first_line && line < first_line + visible) {
            uint64_t x = 18U + (uint64_t)column * 12U;
            uint64_t y = 52U + (uint64_t)(line - first_line) * LINE;
            draw(ch,x,y);
        }
        ++column;
    }
}

static void history_append(char ch)
{
    if (history_count == sizeof(history)) {
        history_head = (history_head + 1U) % (uint32_t)sizeof(history);
        --history_count;
    }
    history[(history_head + history_count) % (uint32_t)sizeof(history)] = ch;
    ++history_count;
    view_offset = 0U;
}

int nuvex_console_initialize(const nuvex_boot_info_t *i)
{
    if(!i||!i->framebuffer_address||i->framebuffer_width<640||i->framebuffer_height<300||
       i->framebuffer_pitch<i->framebuffer_width*4||(i->framebuffer_pitch&3)||i->framebuffer_pixel_format>1||
       i->framebuffer_height>UINT64_MAX/i->framebuffer_pitch||i->framebuffer_pitch*i->framebuffer_height>i->framebuffer_size)return 0;
    fb=(volatile uint32_t *)(uintptr_t)i->framebuffer_address;sw=i->framebuffer_width;sh=i->framebuffer_height;
    pitch=i->framebuffer_pitch/4;format=i->framebuffer_pixel_format;active=1;
    history_head=0U;history_count=0U;view_offset=0U;
    fill(0,0,sw,sh,BG);fill(0,0,sw,36,PANEL);fill(0,35,sw,1,ACCENT);
    draw('N',18,13);draw('U',32,13);draw('V',46,13);draw('E',60,13);draw('X',74,13);
    return 1;
}

int nuvex_console_is_active(void){return active!=0;}
void nuvex_console_deactivate(void){active=0;}
void nuvex_console_clear(void)
{
    if(!active)return;
    history_head=0U;history_count=0U;view_offset=0U;
    fill(0,36,sw,sh-36U,BG);
}

void nuvex_console_scroll(int32_t lines)
{
    if(!active)return;
    if(lines>0) {
        uint32_t amount=(uint32_t)lines;
        if(UINT32_MAX-view_offset<amount)view_offset=UINT32_MAX;
        else view_offset+=amount;
    } else if(lines<0) {
        uint32_t amount=(uint32_t)(-(int64_t)lines);
        view_offset=amount>view_offset?0U:view_offset-amount;
    }
    render_history();
}

void nuvex_console_write_char(char ch)
{
    if(!active)return;
    if(ch=='\b'||ch==127) {
        if(history_count) {
            char last=history_at(history_count-1U);
            if(last!='\n') --history_count;
        }
        view_offset=0U;render_history();return;
    }
    if(ch=='\r')return;
    if((unsigned char)ch<32U && ch!='\n')return;
    history_append(ch);
    render_history();
}
