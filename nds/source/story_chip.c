#ifdef ZATO_STORY_DEMO
#include "story_chip.h"
#include "story_save.h"
#include <nds.h>
#include <nds/arm9/dldi.h>
#include <string.h>

// Restrict this test backend to synchronous virtual AUXSPI. Never program a
// physical flash part: no JEDEC writes, sector erases, or status changes.
enum { SKIP, BUS, TIMED, STATUS, LATCH, READ, CONFIRMED, VERIFY };
volatile uint32_t g_chip_status[8];
static bool enabled;
static bool reject(unsigned why){g_chip_status[0]=why;enabled=false;return false;}
const char *story_chip_reason(void){
    static const char *const reasons[]={"DSi / Slot-1 driver","Slot-1 bus unavailable",
        "No synchronous AUXSPI","Status unsupported","No write latch",
        "Read error","Virtual SPI detected","Write verification failed"};
    return reasons[g_chip_status[0]];
}

static bool free_bus(void){
    return sysGetCardOwner() && !(REG_ROMCTRL&CARD_BUSY) && !(REG_AUXSPICNT&CARD_SPI_BUSY);
}
static bool transfer(uint8_t value,uint8_t *out){
    REG_AUXSPIDATA=value;
    // Bound every poll, including disconnection during a write.
    unsigned left=8192;
    while(REG_AUXSPICNT&CARD_SPI_BUSY)if(!--left)return false;
    if(out)*out=REG_AUXSPIDATA;
    return true;
}
static bool command(uint8_t cmd,uint32_t addr,uint8_t *dst,const uint8_t *src,size_t n){
    if(!free_bus())return false;
    uint16_t old=REG_AUXSPICNT;
    uint16_t ctl=CARD_ENABLE|CARD_SPI_ENABLE|CARD_SPI_BAUD_512KHz;
    REG_AUXSPICNT=ctl|CARD_SPI_HOLD;
    if(!n)REG_AUXSPICNT=ctl;
    bool ok=transfer(cmd,NULL);
    if(n && cmd!=5 && ok)ok=transfer(addr>>16,NULL)&&transfer(addr>>8,NULL)&&transfer(addr,NULL);
    for(size_t i=0;i<n&&ok;i++){
        if(i+1==n)REG_AUXSPICNT=ctl;
        ok=transfer(src?src[i]:0,dst?dst+i:NULL);
    }
    REG_AUXSPICNT=0;
    REG_AUXSPICNT=old;
    return ok;
}
static bool latch(bool on){
    uint8_t status=255;
    bool ok=command(on?6:4,0,NULL,NULL,0)&&command(5,0,&status,NULL,1);
    g_chip_status[on?3:4]=status;
    return ok && status==(on?2:0);
}
bool story_chip_probe(void){
    enabled=false;
    if(isDSiMode() || (io_dldi_data && (io_dldi_data->ioInterface.features&FEATURE_SLOT_NDS)))
        return reject(SKIP);
    if(!free_bus())return reject(BUS);
    // Sample BUSY immediately after a slow, read-only status command. On a
    // real DS the transfer takes hundreds of CPU cycles. Reject timed buses.
    uint16_t old=REG_AUXSPICNT;
    for(int i=0;i<3;i++){
        int irq=enterCriticalSection();
        REG_AUXSPICNT=CARD_ENABLE|CARD_SPI_ENABLE|CARD_SPI_BAUD_512KHz|CARD_SPI_HOLD;
        REG_AUXSPICNT=CARD_ENABLE|CARD_SPI_ENABLE|CARD_SPI_BAUD_512KHz;
        REG_AUXSPIDATA=5;
        uint16_t flags=REG_AUXSPICNT;
        leaveCriticalSection(irq);
        g_chip_status[1]=flags;
        unsigned left=8192;
        while((REG_AUXSPICNT&CARD_SPI_BUSY) && --left){}
        REG_AUXSPICNT=0;
        REG_AUXSPICNT=old;
        if(!left || flags!=(CARD_ENABLE|CARD_SPI_ENABLE|CARD_SPI_BAUD_512KHz))return reject(TIMED);
    }
    uint8_t status=255;
    if(!command(5,0,&status,NULL,1))return reject(BUS);
    g_chip_status[2]=status;
    if(status)return reject(STATUS);
    bool set=latch(true);
    if(!latch(false)||!set)return reject(LATCH);
    // One read with exactly three address bytes and one data byte lets
    // auto-detecting emulators select the correct address width.
    uint8_t ignored;
    if(!command(3,0,&ignored,NULL,1))return reject(READ);
    g_chip_status[0]=CONFIRMED;
    enabled=true;
    return true;
}
bool story_chip_read(uint32_t off,void *dst,size_t n){
    if(!enabled || !dst || off>STORY_SAVE_BYTES || n>STORY_SAVE_BYTES-off)return false;
    if(!command(3,off,dst,NULL,n))return reject(READ);
    g_chip_status[5]+=n;
    return true;
}
bool story_chip_write(uint32_t off,const void *src,size_t n){
    if(!enabled || !src || off>STORY_SAVE_BYTES || n>STORY_SAVE_BYTES-off)return false;
    const uint8_t *p=src;
    uint8_t check[256];
    while(n){
        size_t len=256-(off&255);
        if(len>n)len=n;
        // Page write, never chip erase. Read back every page before proceeding.
        bool ok=latch(true)&&command(0x0a,off,NULL,p,len);
        if(!latch(false)||!ok||!story_chip_read(off,check,len)||memcmp(check,p,len))
            return reject(VERIFY);
        off+=len;p+=len;n-=len;g_chip_status[6]+=len;
    }
    return true;
}
#endif
