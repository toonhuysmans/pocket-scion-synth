#include "display.h"

#if PICO_RP2350
#include <stdio.h>
#include <string.h>

#include "hardware/gpio.h"
#include "hardware/dma.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "vonck.h"

// Pimoroni Pico Display Pack (1.14in ST7789, 240x135).
#define LCD_SPI spi0
#define LCD_SCK 18u
#define LCD_MOSI 19u
#define LCD_CS 17u
#define LCD_DC 16u
#define LCD_BL 20u
#define LCD_X_OFFSET 40u
#define LCD_Y_OFFSET 52u
static unsigned display_generation;
static char old_breadcrumb[10];
static int screensaver_dma = -1;
static bool screensaver_dma_active;
static uint8_t screensaver_frame[240u * 135u * 2u];
static void window(uint16_t x, uint16_t y, uint16_t width, uint16_t height);

static void finish_screensaver_dma(void) {
    if (!screensaver_dma_active) return;
    dma_channel_wait_for_finish_blocking((uint)screensaver_dma);
    gpio_put(LCD_CS, 1);
    screensaver_dma_active = false;
}
static bool begin_frame(void) {
    if (screensaver_dma_active) {
        if (dma_channel_is_busy((uint)screensaver_dma)) return false;
        gpio_put(LCD_CS, 1); screensaver_dma_active = false;
    }
    memset(screensaver_frame, 0, sizeof(screensaver_frame));
    return true;
}
static void submit_frame(void) {
    window(0,0,240,135);gpio_put(LCD_DC,1);gpio_put(LCD_CS,0);
    dma_channel_config config=dma_channel_get_default_config((uint)screensaver_dma);
    channel_config_set_transfer_data_size(&config,DMA_SIZE_8);
    channel_config_set_read_increment(&config,true);
    channel_config_set_write_increment(&config,false);
    channel_config_set_dreq(&config,spi_get_dreq(LCD_SPI,true));
    dma_channel_configure((uint)screensaver_dma,&config,&spi_get_hw(LCD_SPI)->dr,
                          screensaver_frame,sizeof(screensaver_frame),true);
    screensaver_dma_active=true;
}

static void command(uint8_t value) {
    gpio_put(LCD_DC, 0); gpio_put(LCD_CS, 0);
    spi_write_blocking(LCD_SPI, &value, 1); gpio_put(LCD_CS, 1);
}
static void data(const uint8_t *bytes, size_t length) {
    gpio_put(LCD_DC, 1); gpio_put(LCD_CS, 0);
    spi_write_blocking(LCD_SPI, bytes, length); gpio_put(LCD_CS, 1);
}
static void window(uint16_t x, uint16_t y, uint16_t width, uint16_t height) {
    uint8_t col[] = {(uint8_t)((x + LCD_X_OFFSET) >> 8), (uint8_t)(x + LCD_X_OFFSET),
                     (uint8_t)((x + width - 1u + LCD_X_OFFSET) >> 8),
                     (uint8_t)(x + width - 1u + LCD_X_OFFSET)};
    uint8_t row[] = {(uint8_t)((y + LCD_Y_OFFSET) >> 8), (uint8_t)(y + LCD_Y_OFFSET),
                     (uint8_t)((y + height - 1u + LCD_Y_OFFSET) >> 8),
                     (uint8_t)(y + height - 1u + LCD_Y_OFFSET)};
    command(0x2a); data(col, sizeof(col)); command(0x2b); data(row, sizeof(row)); command(0x2c);
}
static uint8_t glyph(char c, unsigned column) {
    static const char *letters = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-:";
    static const uint8_t table[][5] = {
        {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
        {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
        {54,73,73,73,54},{6,73,73,41,30},
        {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
        {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
        {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
        {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
        {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
        {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
        {7,8,112,8,7},{97,81,73,69,67},{8,8,8,8,8},{0,0,0,0,0},
    };
    const char *match = strchr(letters, c);
    if (match == NULL || column >= 5u) return 0;
    return table[(unsigned)(match - letters)][column];
}
static void text(const char *message, uint16_t x, uint16_t y, uint16_t colour) {
    uint16_t cursor = x;
    const uint16_t scale = 2u;
    while (*message != '\0' && cursor + 12u <= 240u) {
        char character = *message;
        if (character >= 'a' && character <= 'z') {
            character = (char)(character - 'a' + 'A');
        }
        uint8_t pixels[12u * 16u * 2u] = {0};
        for (unsigned row = 0; row < 7u; ++row) for (unsigned col = 0; col < 5u; ++col)
            for (unsigned sy = 0; sy < scale; ++sy) for (unsigned sx = 0; sx < scale; ++sx) {
                unsigned px = col * scale + sx;
                unsigned py = row * scale + sy;
                uint16_t p = (glyph(character, col) >> row) & 1u ? colour : 0u;
                pixels[(py * 12u + px) * 2u] = (uint8_t)(p >> 8);
                pixels[(py * 12u + px) * 2u + 1u] = (uint8_t)p;
            }
        // The sixth column and unused bottom row are black separators.
        window(cursor, y, 12, 16); gpio_put(LCD_DC, 1); gpio_put(LCD_CS, 0);
        spi_write_blocking(LCD_SPI, pixels, sizeof(pixels));
        gpio_put(LCD_CS, 1); cursor += 12u; ++message;
    }
}
void display_init(void) {
    spi_init(LCD_SPI, 40000000u);
    gpio_set_function(LCD_SCK, GPIO_FUNC_SPI); gpio_set_function(LCD_MOSI, GPIO_FUNC_SPI);
    gpio_init(LCD_CS); gpio_set_dir(LCD_CS, GPIO_OUT); gpio_put(LCD_CS, 1);
    gpio_init(LCD_DC); gpio_set_dir(LCD_DC, GPIO_OUT); gpio_put(LCD_DC, 1);
    gpio_init(LCD_BL); gpio_set_dir(LCD_BL, GPIO_OUT); gpio_put(LCD_BL, 1);
    sleep_ms(20); command(0x01); sleep_ms(120); command(0x11); sleep_ms(120);
    // The Vonck enclosure mounts the Pico Display Pack upside down relative
    // to the original bench orientation.  MV+MY is the 180-degree counterpart
    // of the former MV+MX landscape transform.
    uint8_t madctl = 0xa0; command(0x36); data(&madctl, 1);
    uint8_t colmod = 0x55; command(0x3a); data(&colmod, 1); command(0x21); command(0x29);
    // Clear once at boot; subsequent status changes update only their text
    // cells so the audio scheduler is not blocked by a full-frame transfer.
    window(0, 0, 240, 135); uint8_t black[2] = {0, 0};
    gpio_put(LCD_DC, 1); gpio_put(LCD_CS, 0);
    for (unsigned i = 0; i < 240u * 135u; ++i) spi_write_blocking(LCD_SPI, black, 2);
    gpio_put(LCD_CS, 1);
    screensaver_dma = dma_claim_unused_channel(true);
}
void display_show_parameter(const char *name, int value, int minimum, int maximum,
                            unsigned program, unsigned bank, bool simulated_sensor) {
    finish_screensaver_dma();
    char line[40];
    static bool shown;
    static unsigned old_program, old_bank;
    static int old_value, old_minimum, old_maximum;
    static bool old_sensor;
    static char old_name[20];
    static unsigned old_generation;
    char shown_name[20];
    snprintf(shown_name, sizeof(shown_name), "%.19s", name);
    if (!shown || old_generation != display_generation || old_program != program || old_bank != bank) {
        snprintf(line, sizeof(line), "INSTRUMENT %u", bank * 16u + program + 1u);
        text(line, 4, 6, 0xffff);
    }
    if (!shown || old_generation != display_generation || strcmp(old_name, shown_name) != 0) { text("                    ", 4, 32, 0); text(shown_name, 4, 32, 0xffe0); }
    if (!shown || old_generation != display_generation || old_value != value) {
        snprintf(line, sizeof(line), "%d", value); text("      ", 4, 52, 0); text(line, 4, 52, 0xffff);
    }
    if (!shown || old_generation != display_generation || old_minimum != minimum || old_maximum != maximum) {
        snprintf(line, sizeof(line), "%d..%d", minimum, maximum); text("          ", 4, 72, 0); text(line, 4, 72, 0x7bef);
    }
    if (!shown || old_sensor != simulated_sensor)
        text(simulated_sensor ? "SENSOR SIM" : "SENSOR LIVE", 4, 108, 0x07ff);
    shown = true; old_program = program; old_bank = bank; old_value = value;
    old_minimum = minimum; old_maximum = maximum; old_sensor = simulated_sensor;
    old_generation = display_generation;
    strncpy(old_name, shown_name, sizeof(old_name) - 1u); old_name[sizeof(old_name) - 1u] = '\0';
}
void display_show_menu_node(const char *name, unsigned index, unsigned count,
                            unsigned program, unsigned bank, bool simulated_sensor) {
    finish_screensaver_dma();
    char line[40];
    char shown_name[20];
    snprintf(shown_name, sizeof(shown_name), "%.19s", name);
    snprintf(line, sizeof(line), "INSTRUMENT %u", bank * 16u + program + 1u);
    text(line, 4, 6, 0xffff);
    text("                    ", 4, 32, 0); text(shown_name, 4, 32, 0xffe0);
    text("                    ", 4, 52, 0);
    snprintf(line, sizeof(line), "%u OF %u", index, count); text(line, 4, 52, 0x07ff);
    text("                    ", 4, 72, 0); text("HOLD A: ENTER", 4, 72, 0x7bef);
    text(simulated_sensor ? "SENSOR SIM" : "SENSOR LIVE", 4, 108, 0x07ff);
    ++display_generation;
}
void display_set_breadcrumb(const char *path) {
    finish_screensaver_dma();
    char shown[10];
    snprintf(shown, sizeof(shown), "%.9s", path);
    if (strcmp(shown, old_breadcrumb) == 0) return;
    text("          ", 120, 108, 0);
    size_t length = strlen(shown);
    uint16_t x = (uint16_t)(236u - (length > 9u ? 9u : length) * 12u);
    text(shown, x, 108, 0xf81f);
    strncpy(old_breadcrumb, shown, sizeof(old_breadcrumb) - 1u);
    old_breadcrumb[sizeof(old_breadcrumb) - 1u] = '\0';
}
void display_clear_band(unsigned band) {
    finish_screensaver_dma();
    if (band >= 14u) return;
    uint16_t y = (uint16_t)(band * 10u);
    uint16_t height = y + 10u <= 135u ? 10u : (uint16_t)(135u - y);
    window(0, y, 240, height);
    uint8_t black[64] = {0};
    gpio_put(LCD_DC, 1); gpio_put(LCD_CS, 0);
    unsigned bytes = 240u * height * 2u;
    while (bytes != 0u) {
        unsigned chunk = bytes > sizeof(black) ? sizeof(black) : bytes;
        spi_write_blocking(LCD_SPI, black, chunk); bytes -= chunk;
    }
    gpio_put(LCD_CS, 1);
    if (band == 13u) { old_breadcrumb[0] = '\0'; ++display_generation; }
}
static const int8_t visual_sine[64] = {
    0,12,25,37,49,60,71,81,90,98,106,112,117,122,125,126,
    127,126,125,122,117,112,106,98,90,81,71,60,49,37,25,12,
    0,-12,-25,-37,-49,-60,-71,-81,-90,-98,-106,-112,-117,-122,-125,-126,
    -127,-126,-125,-122,-117,-112,-106,-98,-90,-81,-71,-60,-49,-37,-25,-12
};
static void visual_pixel(int x,int y,uint16_t colour){
    if(x<0||x>=240||y<0||y>=135)return;
    unsigned p=((unsigned)y*240u+(unsigned)x)*2u;
    screensaver_frame[p]=(uint8_t)(colour>>8u);
    screensaver_frame[p+1u]=(uint8_t)colour;
}
static void visual_line(int x0,int y0,int x1,int y1,uint16_t colour,
                        unsigned dash,unsigned phase){
    int dx=x1>x0?x1-x0:x0-x1,sx=x0<x1?1:-1;
    int dy=y1>y0?y0-y1:y1-y0,sy=y0<y1?1:-1,error=dx+dy;
    unsigned step=0u;
    for(;;){
        if(dash==0u||((step+phase)%(dash*2u))<dash)
            visual_pixel(x0,y0,colour);
        if(x0==x1&&y0==y1)break;
        int twice=error*2;
        if(twice>=dy){error+=dy;x0+=sx;}
        if(twice<=dx){error+=dx;y0+=sy;}
        ++step;
    }
}
static void visual_ellipse(int cx,int cy,int rx,int ry,uint16_t colour,
                           unsigned dash,unsigned phase){
    int px=cx+rx,py=cy;
    for(unsigned i=1u;i<=128u;++i){
        unsigned q=(i*2u)&255u,b=q>>2u,f=q&3u;
        int sn=(visual_sine[b]*(int)(4u-f)+
            visual_sine[(b+1u)&63u]*(int)f)/4;
        unsigned cq=(q+64u)&255u,cb=cq>>2u,cf=cq&3u;
        int cs=(visual_sine[cb]*(int)(4u-cf)+
            visual_sine[(cb+1u)&63u]*(int)cf)/4;
        int x=cx+cs*rx/127,y=cy+sn*ry/127;
        visual_line(px,py,x,y,colour,dash,phase+i);px=x;py=y;
    }
}
static int visual_wave(unsigned x,unsigned frequency,unsigned phase,int amp){
    return visual_sine[((x*frequency+phase)&255u)>>2u]*amp/127;
}
static void visual_character(char character,int x,int y,unsigned scale,
                             uint16_t colour){
    if(character>='a'&&character<='z')character=(char)(character-'a'+'A');
    for(unsigned row=0u;row<7u;++row)for(unsigned column=0u;column<5u;++column){
        if(((glyph(character,column)>>row)&1u)==0u)continue;
        for(unsigned sy=0u;sy<scale;++sy)for(unsigned sx=0u;sx<scale;++sx)
            visual_pixel(x+(int)(column*scale+sx),y+(int)(row*scale+sy),colour);
    }
}
static void visual_text_center(const char *message,int y,unsigned scale,
                               uint16_t colour){
    size_t length=strlen(message);
    unsigned cell=6u*scale;
    if(length*cell>236u)length=236u/cell;
    int x=(240-(int)(length*cell))/2;
    for(size_t i=0u;i<length;++i){
        visual_character(message[i],x+1,y+1,scale,0u);
        visual_character(message[i],x,y,scale,colour);
        x+=(int)cell;
    }
}
static void visual_overlay(uint8_t style,const char *message,int16_t value,
                           uint16_t colour,uint16_t dim,unsigned phase){
    if(style==DISPLAY_OVERLAY_NONE||message==NULL||message[0]=='\0')return;
    if(style==DISPLAY_OVERLAY_PARAMETER){
        char line[38];
        snprintf(line,sizeof(line),(value<0||value>127)?"%s %d!":"%s %d",
                 message,(int)value);
        visual_text_center(line,91,2u,0xffff);
        visual_line(20,119,219,119,dim,0u,0u);
        int normal=value<0?0:value>127?127:(int)value;
        int marker=20+normal*199/127;
        visual_line(20,119,marker,119,colour,0u,0u);
        if(value>=0&&value<=127)
            visual_line(marker,114,marker,124,0xffff,0u,0u);
        else if(value>127){
            int excess_marker=20+((int)value-128)*199/127;
            visual_line(20,125,219,125,dim,2u,phase);
            visual_line(20,125,excess_marker,125,0xf81f,2u,phase);
            visual_line(excess_marker,121,excess_marker,130,0xffff,0u,0u);
        }else{
            int under_marker=219-(-((int)value)-1)*199/126;
            visual_line(20,125,219,125,dim,2u,phase);
            visual_line(under_marker,125,219,125,0x07ff,2u,phase);
            visual_line(under_marker,121,under_marker,130,0xffff,0u,0u);
        }
        return;
    }
    unsigned scale=style==DISPLAY_OVERLAY_WORD&&strlen(message)<=12u?3u:2u;
    int y=style==DISPLAY_OVERLAY_INSTRUMENT?55:
          (135-(int)(7u*scale))/2;
    visual_text_center(message,y,scale,0xffff);
    if(style==DISPLAY_OVERLAY_INSTRUMENT){
        unsigned width=(unsigned)strlen(message)*12u;
        if(width>220u)width=220u;
        int left=(240-(int)width)/2;
        visual_line(left,75,left+(int)width,75,colour,5u,phase);
    }
}
static void visual_extremes(const int16_t macros[4],uint8_t instrument,
                            unsigned phase,uint16_t colour){
    int peak=127;
    int trough=0;
    unsigned peak_macro=0u,trough_macro=0u;
    for(unsigned macro=0u;macro<4u;++macro){
        if(macros[macro]>peak){peak=macros[macro];peak_macro=macro;}
        if(macros[macro]<trough){trough=macros[macro];trough_macro=macro;}
    }
    if(peak>127){
        unsigned excess=(unsigned)peak-127u;
        switch((instrument+peak_macro*3u)&3u){
        case 0u:{ /* displaced scan lines and radial escape */
            unsigned tears=1u+excess/28u;
            for(unsigned tear=0u;tear<tears;++tear){
                unsigned y=(phase*7u+tear*31u+
                            (unsigned)(macros[tear&3u]+127))%135u;
                unsigned shift=2u+(excess+tear*9u)%24u;
                uint8_t *row=&screensaver_frame[y*240u*2u];
                if(((tear+phase)&1u)==0u){
                    memmove(row+shift*2u,row,(240u-shift)*2u);
                    memset(row,0,shift*2u);
                }else{
                    memmove(row,row+shift*2u,(240u-shift)*2u);
                    memset(row+(240u-shift)*2u,0,shift*2u);
                }
                visual_line(0,(int)y,239,(int)y,colour,
                            3u+(tear&3u),phase+tear);
            }
            unsigned rays=2u+excess/32u;
            for(unsigned ray=0u;ray<rays;++ray){
                unsigned a=(phase*5u+ray*47u+excess)&255u;
                int x=120+visual_sine[((a+64u)&255u)>>2u]*150/127;
                int y=67+visual_sine[(a&255u)>>2u]*92/127;
                visual_line(120,67,x,y,ray&1u?0xffff:colour,
                            2u+(excess/24u),phase+ray);
            }
            break;}
        case 1u:{ /* expanding contour echoes */
            unsigned echoes=3u+excess/18u;
            int cx=120+visual_sine[(phase&255u)>>2u]*(int)excess/42;
            int cy=67+visual_sine[((phase+64u)&255u)>>2u]*(int)excess/70;
            for(unsigned echo=0u;echo<echoes;++echo){
                int radius=8+(int)((phase*2u+echo*19u)%(38u+excess/2u));
                visual_ellipse(cx,cy,radius,radius/2+5,
                    echo%3u?colour:0xffff,2u+excess/30u,phase+echo);
            }
            break;}
        case 2u:{ /* branching fractures */
            unsigned fractures=2u+excess/22u;
            for(unsigned fracture=0u;fracture<fractures;++fracture){
                int x=18+(int)((fracture*53u+phase*3u)%204u);
                int previous=x;
                for(int y=0;y<=135;y+=9){
                    int next=x+visual_wave((unsigned)y,3u,
                        phase+fracture*29u,5+(int)excess/13);
                    visual_line(previous,y-9,next,y,
                        fracture&1u?0xffff:colour,2u,phase+fracture);
                    previous=next;
                }
            }
            break;}
        default:{ /* orbital overload */
            unsigned orbits=3u+excess/24u;
            for(unsigned orbit=0u;orbit<orbits;++orbit){
                int rx=25+(int)orbit*14+(int)excess/5;
                int ry=10+(int)orbit*7+(int)excess/10;
                visual_ellipse(120,67,rx,ry,orbit&1u?colour:0xffff,
                               3u+excess/26u,phase+orbit*7u);
                unsigned a=(phase*3u+orbit*41u)&255u;
                int x=120+visual_sine[((a+64u)&255u)>>2u]*rx/127;
                int y=67+visual_sine[(a&255u)>>2u]*ry/127;
                visual_line(120,67,x,y,colour,2u,phase+orbit);
            }
            break;}
        }
    }
    if(trough<0){
        unsigned depth=(unsigned)-trough;
        switch((instrument*3u+trough_macro)&3u){
        case 0u:{ /* erased bands and inward folds */
            unsigned voids=1u+depth/25u;
            for(unsigned band=0u;band<voids;++band){
                int y=(int)((phase*2u+band*29u+depth)%135u);
                unsigned height=1u+depth/43u;
                for(unsigned row=0u;row<height&&y+(int)row<135;++row)
                    memset(&screensaver_frame[(unsigned)(y+(int)row)*480u],
                           0,480u);
            }
            unsigned folds=2u+depth/22u;
            for(unsigned fold=0u;fold<folds;++fold){
                unsigned a=(phase*2u+fold*37u+depth)&255u;
                int outer_x=120+visual_sine[((a+64u)&255u)>>2u]*
                            (112-(int)(depth/3u))/127;
                int outer_y=67+visual_sine[(a&255u)>>2u]*
                            (62-(int)(depth/4u))/127;
                int inner_x=120+(outer_x-120)*(127-(int)depth)/127;
                int inner_y=67+(outer_y-67)*(127-(int)depth)/127;
                visual_line(outer_x,outer_y,inner_x,inner_y,
                            fold&1u?0x07ff:colour,
                            3u+depth/28u,phase+fold);
            }
            break;}
        case 1u:{ /* imploding black contours */
            unsigned rings=2u+depth/20u;
            for(unsigned ring=0u;ring<rings;++ring){
                int radius=10+(int)((phase+ring*17u)%(65u-depth/3u));
                unsigned thickness=1u+depth/38u;
                for(unsigned edge=0u;edge<thickness;++edge)
                    visual_ellipse(120,67,radius+(int)edge,
                        radius/2+(int)edge,0u,0u,0u);
            }
            visual_ellipse(120,67,8+(int)(127u-depth)/5,
                           5+(int)(127u-depth)/9,colour,2u,phase);
            break;}
        case 2u:{ /* granular dissolution */
            unsigned spacing=depth>84u?3u:depth>42u?4u:6u;
            for(unsigned y=0u;y<135u;y+=spacing)
                for(unsigned x=0u;x<240u;x+=spacing)
                    if(((x*13u+y*7u+phase*5u+trough_macro*19u)&127u)<depth)
                        visual_pixel((int)x,(int)y,0u);
            unsigned remnants=2u+(127u-depth)/32u;
            for(unsigned line=0u;line<remnants;++line)
                visual_line(0,20+(int)line*29,239,
                    67+(int)line*5,colour,5u+depth/24u,phase+line);
            break;}
        default:{ /* horizon collapse */
            unsigned collapse=depth/3u;
            if(collapse>55u)collapse=55u;
            for(unsigned y=0u;y<collapse;++y){
                memset(&screensaver_frame[y*480u],0,480u);
                memset(&screensaver_frame[(134u-y)*480u],0,480u);
            }
            int upper=(int)collapse;
            int lower=134-(int)collapse;
            visual_line(0,upper,239,upper,colour,4u+depth/28u,phase);
            visual_line(0,lower,239,lower,0xffff,4u+depth/28u,phase+3u);
            break;}
        }
    }
}
void display_screensaver_step(uint8_t phase, uint8_t motion,
                              uint8_t density, uint8_t sensor,
                              uint8_t instrument,
                              const int16_t macro_values[4],
                              uint8_t overlay_style,
                              const char *overlay,
                              int16_t overlay_value) {
    if (!begin_frame()) return;
    uint8_t bounded_macros[4];
    for(unsigned macro=0u;macro<4u;++macro){
        int value=macro_values[macro];
        if(value<0)value=0;
        if(value>255)value=255;
        bounded_macros[macro]=(uint8_t)value;
    }
    const uint8_t *macros=bounded_macros;
    const vonck_instrument_meta_t *meta=vonck_instrument(instrument);
    uint8_t red=(uint8_t)((meta->palette[0]*(96u+macros[0]/4u))/127u);
    uint8_t green=(uint8_t)((meta->palette[1]*(96u+macros[2]/4u))/127u);
    uint8_t blue=(uint8_t)((meta->palette[2]*(96u+macros[3]/4u))/127u);
    uint16_t c=(uint16_t)(((red&0xf8u)<<8u)|((green&0xfcu)<<3u)|(blue>>3u));
    uint16_t dim=(uint16_t)((((red/2u)&0xf8u)<<8u)|
        (((green/2u)&0xfcu)<<3u)|((blue/2u)>>3u));
    unsigned t=(unsigned)phase*3u+motion;
    unsigned dash=2u+macros[3]/24u+(127u-density)/48u;
    int drive=4+(int)macros[0]/8+(int)sensor/12+(int)density/24;
    switch(instrument&31u){
    case 0: /* Rough Sea */
        for(int row=0;row<7;++row){int last=62+row*8;
            for(int x=0;x<240;x+=3){int y=62+row*8+
                visual_wave((unsigned)x,2u+(unsigned)(row&1),t+row*19u,drive);
                visual_line(x-3,last,x,y,row<3?c:dim,dash,t);last=y;}}break;
    case 1: /* Forest After Rain */
        for(int x=5;x<240;x+=11){int y=(int)((t+x*7u)%150u)-12;
            visual_line(x,y,x-2,y+8,c,0u,0u);}
        for(int x=0;x<240;x+=4){int y=28+visual_wave((unsigned)x,2u,t,10+macros[0]/10);
            visual_line(x-4,28+visual_wave((unsigned)(x-4),2u,t,10),x,y,dim,0u,0u);}break;
    case 2: /* Black Ice */
        for(int branch=0;branch<9;++branch){int x=120,y=67;
            for(int n=0;n<5;++n){int nx=x+((branch*37+n*19+(int)t)%31)-15;
                int ny=y+8+n*2;visual_line(x,y,nx,ny,n?dim:c,0u,0u);x=nx;y=ny;}}break;
    case 3: /* Subterranean River */
        for(int band=0;band<6;++band){int last=20+band*17;
            for(int y=0;y<135;y+=3){int x=110+band*5+
                visual_wave((unsigned)y,2u,t+band*23u,28+macros[1]/8);
                visual_line(last,y-3,x,y,band<2?c:dim,dash,t);last=x;}}break;
    case 4: /* Lunar Tides */
        for(int orbit=0;orbit<7;++orbit)visual_ellipse(120,67,
            20+orbit*14,8+orbit*7,c,orbit&1?dash:0u,t+orbit*5u);
        visual_ellipse(120+visual_wave(t,1u,0u,36),67,8,8,0xffff,0u,0u);break;
    case 5: /* Desert Radio */
        for(int y=10;y<130;y+=9)visual_line(8,y,232,y,dim,4u+(unsigned)y/14u,t);
        for(int x=0;x<240;x+=2){int y=67+visual_wave((unsigned)x,3u,t,
            8+macros[1]/5);visual_pixel(x,y,c);}break;
    case 6: /* Polar Dawn */
        for(int ribbon=0;ribbon<8;++ribbon){int last=0;
            for(int x=0;x<240;x+=3){int y=24+ribbon*10+
                visual_wave((unsigned)x,1u+(unsigned)(ribbon%3),t+ribbon*13u,
                8+macros[3]/10);visual_line(x-3,last,x,y,ribbon<3?c:dim,0u,0u);last=y;}}break;
    case 7: /* Volcanic Snow */
        for(int i=0;i<90;++i){int x=(i*73+(int)t*2)%240;
            int y=(i*41+(int)t*(1+i%3))%135;visual_pixel(x,y,i%4?dim:c);}
        for(int x=20;x<220;x+=10)visual_line(120,118,x,
            70+visual_wave((unsigned)x,2u,t,10),c,dash,t);break;
    case 8: /* Optimistic Dreams */
        for(int ray=0;ray<18;++ray){unsigned a=(unsigned)ray*14u+t;
            int x=120+visual_sine[((a+64u)&255u)>>2u]*(35+macros[2]/2)/127;
            int y=90+visual_sine[(a&255u)>>2u]*(22+macros[2]/4)/127;
            visual_line(120,90,x,y,c,dash,t);}
        visual_ellipse(120,90,18+macros[0]/8,12+macros[0]/12,c,0u,0u);break;
    case 9: /* Memory Fog */
        for(int y=18;y<125;y+=8){int offset=visual_wave((unsigned)y,1u,t,30);
            visual_line(offset,y,239+offset,y,(y/8)&1?dim:c,8u+macros[1]/8,t+y);}break;
    case 10: /* Deep Sleep */
        for(int ring=1;ring<9;++ring)visual_ellipse(120,67,
            ring*(8+macros[0]/32),ring*(4+macros[1]/48),ring&1?c:dim,
            dash,t+ring*7u);break;
    case 11: /* Friendly Ghosts */
        for(int g=0;g<5;++g){int x=30+g*45+visual_wave(t,1u,g*30u,8);
            int y=48+visual_wave(t,1u,g*21u,14);visual_ellipse(x,y,13,18,c,0u,0u);
            visual_line(x-13,y,x-9,y+35,dim,dash,t+g);
            visual_line(x+13,y,x+9,y+35,dim,dash,t+g);visual_pixel(x-5,y-3,0xffff);visual_pixel(x+5,y-3,0xffff);}break;
    case 12: /* Quiet Emergency */
        for(int ring=0;ring<6;++ring)visual_ellipse(120,67,15+ring*17,
            8+ring*9,ring==((int)t/8)%6?0xffff:(ring&1?c:dim),8u,t);
        visual_line(120,18,120,115,c,dash,t);break;
    case 13: /* Velvet Gravity */
        for(int x=0;x<240;x+=8){int y=18+(x-120)*(x-120)/(150+macros[0]);
            visual_line(x,y,120,125,x%16?dim:c,dash,t+x);}break;
    case 14: /* Carnival at Dusk */
    case 22: /* Broken Carousel */
        visual_ellipse(120,67,50+macros[2]/4,50,dim,dash,t);
        for(int spoke=0;spoke<16;++spoke){unsigned a=spoke*16u+t;
            int x=120+visual_sine[((a+64u)&255u)>>2u]*55/127;
            int y=67+visual_sine[(a&255u)>>2u]*50/127;
            visual_line(120,67,x,y,(instrument==22&&spoke%3==0)?dim:c,
                instrument==22?dash:0u,t);}break;
    case 15: /* Infinite Stairwell */
        for(int stair=0;stair<18;++stair){int x=20+((stair*13+(int)t)%210);
            int y=125-stair*6;visual_line(x,y,x+20,y,c,0u,0u);
            visual_line(x+20,y,x+20,y-6,dim,0u,0u);}break;
    case 16: /* Paper Birds */
        for(int bird=0;bird<18;++bird){int x=(bird*47+(int)t*2)%260-10;
            int y=15+(bird*31)%105;int wing=4+(bird+macros[0]/16)%9;
            visual_line(x-wing,y+wing/2,x,y,c,0u,0u);visual_line(x,y,x+wing,y+wing/2,c,0u,0u);}break;
    case 17: /* Glass Garden */
        for(int stem=0;stem<12;++stem){int x=12+stem*20;
            int top=35+(stem*17+(int)t)%55;visual_line(x,128,x,top,dim,0u,0u);
            for(int petal=0;petal<6;++petal){unsigned a=petal*43u+t;
                int px=x+visual_sine[((a+64u)&255u)>>2u]*(7+macros[0]/24)/127;
                int py=top+visual_sine[(a&255u)>>2u]*7/127;
                visual_line(x,top,px,py,c,0u,0u);}}break;
    case 18: /* Clockwork Insects */
        for(int bug=0;bug<12;++bug){int x=15+(bug*67+(int)t)%220,y=18+(bug*29)%100;
            visual_ellipse(x,y,5,8,c,0u,0u);for(int leg=-1;leg<=1;leg+=2){
                visual_line(x,y-3,x+leg*10,y-8,dim,0u,0u);
                visual_line(x,y+3,x+leg*10,y+8,dim,0u,0u);}}break;
    case 19: /* Electric Orchard */
        visual_line(120,130,120,30,c,0u,0u);
        for(int branch=0;branch<20;++branch){int side=branch&1?1:-1,y=112-branch*4;
            int x=120+side*(18+(branch*7)%70);visual_line(120,y,x,y-15,dim,0u,0u);
            visual_ellipse(x,y-15,3+(branch%4),3+(branch%4),
                branch==((int)t/4)%20?0xffff:c,0u,0u);}break;
    case 20: /* Plastic Jungle */
        for(int vine=0;vine<18;++vine){int last=vine*14;
            for(int y=0;y<135;y+=4){int x=vine*14+
                visual_wave((unsigned)y,2u,t+vine*11u,10+macros[2]/10);
                visual_line(last,y-4,x,y,vine%3?dim:c,dash,t+vine);last=x;}}break;
    case 21: /* Sleeping Machines */
        for(int gear=0;gear<7;++gear){int x=24+gear*34,y=42+(gear&1)*42;
            int r=12+(gear%3)*4;visual_ellipse(x,y,r,r,c,dash,t+gear*8u);
            for(int tooth=0;tooth<8;++tooth){unsigned a=tooth*32u+t;
                int x2=x+visual_sine[((a+64u)&255u)>>2u]*(r+6)/127;
                int y2=y+visual_sine[(a&255u)>>2u]*(r+6)/127;
                visual_line(x,y,x2,y2,dim,0u,0u);}}break;
    case 23: /* Neon Traffic */
        for(int lane=0;lane<9;++lane){int x=120+(lane-4)*12;
            visual_line(120,20,x*2-120,134,lane&1?c:dim,dash,t+lane);}
        for(int car=0;car<25;++car){int y=(car*37+(int)t*3)%130;
            int x=120+(car%7-3)*(8+y/7);visual_line(x,y,x+5,y,0xffff,0u,0u);}break;
    case 24: /* Solar Bloom */
        for(int petal=0;petal<24;++petal){unsigned a=petal*11u+t;
            int x=120+visual_sine[((a+64u)&255u)>>2u]*(30+macros[1]/2)/127;
            int y=67+visual_sine[(a&255u)>>2u]*(20+macros[1]/3)/127;
            visual_ellipse(x,y,10+macros[0]/20,5+macros[0]/30,c,dash,t+petal);}
        visual_ellipse(120,67,16,16,0xffff,0u,0u);break;
    case 25: /* Magnetic Storm */
        for(int field=0;field<12;++field){int ry=8+field*5;
            visual_ellipse(120,67,105-field*5,ry,field&1?c:dim,dash,
                t+field*7u);}visual_line(20,67,220,67,0xffff,dash,t);break;
    case 26: /* Empty Cathedral */
        for(int arch=0;arch<7;++arch){int x=20+arch*33;
            visual_line(x,125,x,55,dim,0u,0u);visual_ellipse(x+16,55,16,
                25+macros[0]/10,c,dash,t+arch);}visual_line(5,125,235,125,c,0u,0u);break;
    case 27: /* Rusted Satellites */
        for(int orbit=0;orbit<8;++orbit){visual_ellipse(120,67,
            25+orbit*13,10+orbit*6,dim,dash,t+orbit*11u);
            unsigned a=t+orbit*31u;int x=120+visual_sine[((a+64u)&255u)>>2u]*(25+orbit*13)/127;
            int y=67+visual_sine[(a&255u)>>2u]*(10+orbit*6)/127;
            visual_ellipse(x,y,3,3,c,0u,0u);}break;
    case 28: /* Fever Geometry */
        for(int shape=0;shape<13;++shape){int cx=20+(shape*53)%210,cy=15+(shape*37)%110;
            int sides=3+shape%6,r=8+shape%13,px=cx+r,py=cy;
            for(int side=1;side<=sides;++side){unsigned a=(unsigned)side*256u/(unsigned)sides+t;
                int x=cx+visual_sine[((a+64u)&255u)>>2u]*r/127;
                int y=cy+visual_sine[(a&255u)>>2u]*r/127;
                visual_line(px,py,x,y,shape%3?dim:c,dash,t+shape);px=x;py=y;}}break;
    case 29: /* City Underwater */
        for(int x=5;x<240;x+=14){int h=12+(x*17)%65;
            visual_line(x,130,x,130-h,dim,0u,0u);visual_line(x,130-h,x+10,130-h,c,0u,0u);}
        for(int row=0;row<5;++row){int last=30+row*8;
            for(int x=0;x<240;x+=4){int y=30+row*8+visual_wave((unsigned)x,2u,t+row*13u,5);
                visual_line(x-4,last,x,y,c,dash,t);last=y;}}break;
    case 30: /* Star Nursery */
        for(int star=0;star<80;++star){unsigned a=star*37u+t;
            int radius=3+star*2;int x=120+visual_sine[((a+64u)&255u)>>2u]*radius/127;
            int y=67+visual_sine[(a&255u)>>2u]*(radius*2/3)/127;
            visual_pixel(x,y,star%7?dim:(star==((int)t)%80?0xffff:c));}break;
    default: /* Edge of Signal */
        for(int row=0;row<11;++row){int y=12+row*11,last=y;
            for(int x=0;x<240;x+=5){int next=y+visual_wave((unsigned)x,3u,t+row*17u,5+macros[2]/16);
                if(((x/5+row+(int)t/4)%7)!=0)visual_line(x-5,last,x,next,
                    row%3?dim:c,dash,t+row);last=next;}}break;
    }
    visual_extremes(macro_values,instrument,t,c);
    visual_overlay(overlay_style,overlay,overlay_value,c,dim,t);
    submit_frame();
}
bool display_show_word(const char *word) {
    if (!begin_frame()) return false;
    old_breadcrumb[0] = '\0';
    ++display_generation;
    size_t length = strlen(word);
    unsigned scale = length <= 9u ? 4u : 2u;
    unsigned cell_width = 6u * scale;
    if (length * cell_width > 236u) length = 236u / cell_width;
    unsigned x0 = (240u - length * cell_width) / 2u;
    unsigned y0 = (135u - 7u * scale) / 2u;
    for (unsigned character = 0; character < length; ++character) {
        char c = word[character];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        for (unsigned row = 0; row < 7u; ++row) for (unsigned column = 0; column < 5u; ++column) {
            if (((glyph(c, column) >> row) & 1u) == 0u) continue;
            for (unsigned sy = 0; sy < scale; ++sy) for (unsigned sx = 0; sx < scale; ++sx) {
                unsigned x = x0 + character * cell_width + column * scale + sx;
                unsigned y = y0 + row * scale + sy;
                unsigned pixel = (y * 240u + x) * 2u;
                screensaver_frame[pixel] = 0xffu;
                screensaver_frame[pixel + 1u] = 0xffu;
            }
        }
    }
    submit_frame();
    return true;
}
#else
void display_init(void) {}
void display_show_parameter(const char *name, int value, int minimum, int maximum,
                            unsigned program, unsigned bank, bool simulated_sensor) {
    (void)name; (void)value; (void)minimum; (void)maximum; (void)program; (void)bank; (void)simulated_sensor;
}
void display_show_menu_node(const char *name, unsigned index, unsigned count,
                            unsigned program, unsigned bank, bool simulated_sensor) {
    (void)name; (void)index; (void)count; (void)program; (void)bank; (void)simulated_sensor;
}
void display_set_breadcrumb(const char *path) { (void)path; }
void display_clear_band(unsigned band) { (void)band; }
void display_screensaver_step(uint8_t phase, uint8_t motion,
                              uint8_t density, uint8_t sensor,
                              uint8_t instrument,
                              const int16_t macros[4],
                              uint8_t overlay_style,
                              const char *overlay,
                              int16_t overlay_value) {
    (void)phase; (void)motion; (void)density; (void)sensor;
    (void)instrument; (void)macros; (void)overlay_style;
    (void)overlay; (void)overlay_value;
}
bool display_show_word(const char *word) { (void)word; return false; }
#endif
