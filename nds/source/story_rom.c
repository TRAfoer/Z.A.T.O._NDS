#ifdef ZATO_STORY_DEMO
#include "story_rom.h"
#include "story_stamp.h"
#include <nds.h>
#include <nds/arm9/dldi.h>
#include <fat.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

// Ordinary launchers, DSi SD and direct cartridge readers keep the SDK path.
bool story_needs_search(int argc,char **argv)
{
    const char *arg=argc>0 && argv?argv[0]:NULL;
    if(arg && (!strncmp(arg,"fat:/",5) || !strncmp(arg,"sd:/",4))){
        size_t len=strlen(arg);
        if(len>=8 && !strcasecmp(arg+len-4,".nds"))return false;
    }
    return !isDSiMode() && io_dldi_data &&
           (io_dldi_data->ioInterface.features & FEATURE_MEDIUM_CANREAD);
}

// Stable within this build even if a launcher changes the DLDI driver in RAM.
const unsigned char story_rom_stamp[16]=STORY_STAMP;
static int match(const char *path)
{
    struct stat st;
    if(stat(path,&st))return -1;
    if(st.st_size<0x4000 || st.st_size>=128*1024*1024)return 0;
    FILE *fp=fopen(path,"rb");
    if(!fp)return -1;
    uint32_t header[0x214/4];
    int result=0;
    if(fread(header,1,sizeof header,fp)!=sizeof header)result=-1;
    else if(header[0x210/4]==(uint32_t)st.st_size && header[0x20/4]==0x4000 &&
            header[0x28/4]==0x02000000 && header[0x84/4]==0x4000){
        unsigned char id[sizeof story_rom_stamp];
        uintptr_t offset=(uintptr_t)story_rom_stamp-0x02000000;
        if(offset+sizeof id<=header[0x2c/4] && offset+0x4000+sizeof id<=(uintptr_t)st.st_size){
            if(fseek(fp,(long)(offset+0x4000),SEEK_SET) || fread(id,1,sizeof id,fp)!=sizeof id)result=-1;
            else result=!memcmp(id,story_rom_stamp,sizeof id);
        }
    }
    return fclose(fp)?-1:result;
}

// Iterative traversal bounds both stack and open handles. Never guess which
// copy owns the save if the search is ambiguous or interrupted.
const char *story_find_rom(char out[512])
{
    static char path[512];
    struct { DIR *dir; unsigned len; } stack[48];
    unsigned depth=0;
    out[0]=0;
    if(!fatInitDefault())return "Cannot mount flashcard FAT.";
    strcpy(path,"fat:/");
    stack[0].dir=opendir(path); stack[0].len=5;
    if(!stack[0].dir)return "Cannot read flashcard root.";
    const char *error=NULL;
    for(;;){
        unsigned len=stack[depth].len;
        errno=0;
        struct dirent *e=readdir(stack[depth].dir);
        if(!e){
            if(errno){error="Cannot read directory.";break;}
            if(!depth)break;
            closedir(stack[depth--].dir);
            continue;
        }
        const char *name=e->d_name;
        if(!strcmp(name,".") || !strcmp(name,".."))continue;
        bool dir=e->d_type==DT_DIR;
        size_t n=strlen(name);
        if(!dir && (n<4 || strcasecmp(name+n-4,".nds")))continue;
        if(len+n+dir>=sizeof path || (dir && depth+1>=48)){
            error="Path too long or too deep.";break;
        }
        memcpy(path+len,name,n+1);
        if(dir){
            len+=n;
            DIR *next=opendir(path);
            if(!next){error="Cannot open subdirectory.";break;}
            path[len++]='/';
            stack[++depth].dir=next;
            stack[depth].len=len;
        }else{
            int found=match(path);
            if(found<0){error="Cannot read NDS file.";break;}
            if(!found)continue;
            if(out[0]){error="Multiple copies. Keep one NDS.";break;}
            strcpy(out,path);
        }
    }
    for(unsigned i=0;i<=depth;i++)closedir(stack[i].dir);
    return error?error:out[0]?NULL:"No matching NDS on card.";
}
#endif
