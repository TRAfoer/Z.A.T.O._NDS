#include "story_save_fat.h"
#include "story_save.h"
#include "story_chip.h"
#include <fat.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
bool story_save_fat_existing(const char *path)
{
    if(!fatInitDefault())return false;
    struct stat st;
    if(stat(path,&st)==0)return st.st_size!=0;
    return errno!=ENOENT;
}
bool story_save_fat_path(char*out,size_t size,int argc,char*const argv[])
{
    if(!out||!size)return false;
    const char*path=argc>0&&argv&&argv[0]?argv[0]:NULL;
    if(path&&(!strncmp(path,"fat:/",5)||!strncmp(path,"sd:/",4))&&!strstr(path,"/../")&&!strchr(path,'\\')){
        size_t length=strlen(path);
        if(length>=4&&path[length-4]=='.'&&tolower((unsigned char)path[length-3])=='n'&&
           tolower((unsigned char)path[length-2])=='d'&&tolower((unsigned char)path[length-1])=='s'){
            if(length+1>size)return false;
            memcpy(out,path,length-3);memcpy(out+length-3,"sav",4);return true;
        }
    }
#ifdef ZATO_STORY_DIAGNOSTICS
    const char*fallback="fat:/ZATO_Diagnostics.sav";
#else
    const char*fallback="fat:/ZATO_Story_Chain.sav";
#endif
    if(strlen(fallback)+1>size)return false;
    strcpy(out,fallback);return true;
}
static char chip_note[64];
const char *story_chip_note(void){return chip_note;}
bool story_save_fat_open(int argc,char*const argv[],const uint8_t identity[32])
{
    char path[512];
    bool valid=story_save_fat_path(path,sizeof(path),argc,argv);
    // A usable chip does not require FAT to be mounted. Only an erased chip
    // needs the extra check for prior progress on the card.
    if(story_save_open_chip(identity,valid?path:NULL)){
        snprintf(chip_note,sizeof chip_note,"Virtual SPI confirmed");
        return true;
    }
    snprintf(chip_note,sizeof chip_note,"%s",*story_save_error()?story_save_error():story_chip_reason());
    if(!valid){
        story_save_disable("S01 Invalid save path");return false;
    }
    errno=0;
    if(!fatInitDefault()){
        char reason[64];
        snprintf(reason,sizeof(reason),"S02 FAT mount failed (errno %d)",errno);
        story_save_disable(reason);return false;
    }
    return story_save_open(path,identity);
}
