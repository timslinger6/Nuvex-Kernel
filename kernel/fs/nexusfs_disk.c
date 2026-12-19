#include <nuvex/nexusfs_disk.h>

#define SB_CRC_OFFSET 508U
#define INODE_CRC_OFFSET 124U
#define BITS_PER_BLOCK (NEXUSFS_BLOCK_SIZE * 8U)
#define ROOT_ID 1U

static const uint8_t g_magic[8] = {'N','E','X','U','S','F','S','1'};

static void bytes_zero(uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i) p[i] = 0;
}
static void bytes_copy(uint8_t *d, const uint8_t *s, uint64_t n)
{
    for (uint64_t i = 0; i < n; ++i) d[i] = s[i];
}
static void put32(uint8_t *p, uint32_t v)
{
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}
static void put64(uint8_t *p, uint64_t v)
{
    put32(p,(uint32_t)v); put32(p+4,(uint32_t)(v>>32));
}
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint64_t get64(const uint8_t *p)
{
    return (uint64_t)get32(p) | ((uint64_t)get32(p+4)<<32);
}
static uint64_t ceil_div(uint64_t a, uint64_t b) { return a/b + (a%b != 0U); }

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint64_t size)
{
    for (uint64_t i=0; i<size; ++i) {
        crc ^= data[i];
        for (uint32_t bit=0; bit<8U; ++bit) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1U);
            crc = (crc >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return crc;
}

uint32_t nexusfs_disk_crc32(const void *data, uint32_t size)
{
    if (data == 0) return 0U;
    return ~crc32_update(0xFFFFFFFFU, (const uint8_t *)data, size);
}
static int device_valid(const nexusfs_block_device_t *d)
{
    return d != 0 && d->read_block != 0 && d->block_count > 0U;
}
static void encode_inode(uint8_t out[NEXUSFS_INODE_SIZE], uint64_t id,
    uint64_t parent, uint64_t size, uint64_t first, uint64_t blocks,
    uint32_t type, uint32_t data_crc32, const char *name)
{
    bytes_zero(out, NEXUSFS_INODE_SIZE);
    put64(out,id); put64(out+8,parent); put64(out+16,size);
    put64(out+24,first); put64(out+32,blocks); put32(out+40,type); put32(out+44,data_crc32);
    if (name != 0) {
        uint32_t i=0;
        while (i<NEXUSFS_NAME_MAX && name[i] != 0) { out[48U+i]=(uint8_t)name[i]; ++i; }
    }
    put32(out+INODE_CRC_OFFSET,nexusfs_disk_crc32(out,INODE_CRC_OFFSET));
}
static int decode_inode(const uint8_t in[NEXUSFS_INODE_SIZE], nexusfs_node_info_t *info)
{
    if (get32(in+INODE_CRC_OFFSET) != nexusfs_disk_crc32(in,INODE_CRC_OFFSET)) return 0;
    uint64_t id=get64(in);
    uint32_t type=get32(in+40);
    if (id==0U || (type!=NEXUSFS_NODE_FILE && type!=NEXUSFS_NODE_DIRECTORY)) return 0;
    info->id=id; info->parent_id=get64(in+8); info->size=get64(in+16);
    info->first_block=get64(in+24); info->block_count=get64(in+32);
    info->type=(nexusfs_node_type_t)type; info->data_crc32=get32(in+44);
    uint32_t i=0;
    while (i<NEXUSFS_NAME_MAX && in[48U+i]!=0U) { info->name[i]=(char)in[48U+i]; ++i; }
    info->name[i]=0;
    return i != 0U;
}
static nexusfs_status_t inode_read(nexusfs_t *fs, uint64_t id, uint8_t out[NEXUSFS_INODE_SIZE])
{
    if (!fs || !fs->mounted || id==0U || id>fs->volume.inode_count) return NEXUSFS_ERROR_INVALID_ARGUMENT;
    uint64_t byte=(id-1U)*NEXUSFS_INODE_SIZE;
    uint64_t lba=fs->volume.inode_start+byte/NEXUSFS_BLOCK_SIZE;
    uint8_t block[NEXUSFS_BLOCK_SIZE];
    if (!fs->device->read_block(fs->device->context,lba,block)) return NEXUSFS_ERROR_IO;
    bytes_copy(out,block+(uint32_t)(byte%NEXUSFS_BLOCK_SIZE),NEXUSFS_INODE_SIZE);
    return NEXUSFS_OK;
}
static nexusfs_status_t inode_write(nexusfs_t *fs, uint64_t id, const uint8_t in[NEXUSFS_INODE_SIZE])
{
    if (id==0U || id>fs->volume.inode_count) return NEXUSFS_ERROR_INVALID_ARGUMENT;
    uint64_t byte=(id-1U)*NEXUSFS_INODE_SIZE;
    uint64_t lba=fs->volume.inode_start+byte/NEXUSFS_BLOCK_SIZE;
    uint8_t block[NEXUSFS_BLOCK_SIZE];
    if (!fs->device->read_block(fs->device->context,lba,block)) return NEXUSFS_ERROR_IO;
    bytes_copy(block+(uint32_t)(byte%NEXUSFS_BLOCK_SIZE),in,NEXUSFS_INODE_SIZE);
    return fs->device->write_block(fs->device->context,lba,block) ? NEXUSFS_OK : NEXUSFS_ERROR_IO;
}
static nexusfs_status_t bitmap_change(nexusfs_t *fs, uint64_t start, uint64_t count, int set)
{
    uint64_t end=start+count;
    if (end<start || end>fs->volume.total_blocks) return NEXUSFS_ERROR_CORRUPT;
    while (start<end) {
        uint64_t bitmap_index=start/BITS_PER_BLOCK;
        uint64_t limit=(bitmap_index+1U)*BITS_PER_BLOCK;
        if (limit>end) limit=end;
        uint8_t block[NEXUSFS_BLOCK_SIZE];
        if (!fs->device->read_block(fs->device->context,fs->volume.bitmap_start+bitmap_index,block)) return NEXUSFS_ERROR_IO;
        for (uint64_t bit=start;bit<limit;++bit) {
            uint32_t byte=(uint32_t)((bit% BITS_PER_BLOCK)/8U);
            uint8_t mask=(uint8_t)(1U<<(bit&7U));
            if (set) block[byte]|=mask; else block[byte]&=(uint8_t)~mask;
        }
        if (!fs->device->write_block(fs->device->context,fs->volume.bitmap_start+bitmap_index,block)) return NEXUSFS_ERROR_IO;
        start=limit;
    }
    return NEXUSFS_OK;
}
static nexusfs_status_t bitmap_get(nexusfs_t *fs, uint64_t bit, int *used)
{
    uint8_t block[NEXUSFS_BLOCK_SIZE];
    uint64_t index=bit/BITS_PER_BLOCK;
    if (!used || !fs->device->read_block(fs->device->context,fs->volume.bitmap_start+index,block)) return NEXUSFS_ERROR_IO;
    uint32_t byte=(uint32_t)((bit%BITS_PER_BLOCK)/8U);
    *used=(block[byte]&(uint8_t)(1U<<(bit&7U)))!=0U;
    return NEXUSFS_OK;
}
static nexusfs_status_t allocate_blocks(nexusfs_t *fs, uint64_t count, uint64_t *first)
{
    if (!first) return NEXUSFS_ERROR_INVALID_ARGUMENT;
    *first=0;
    if (count==0U) return NEXUSFS_OK;
    uint64_t run=0,start=0;
    for (uint64_t b=fs->volume.data_start;b<fs->volume.total_blocks;++b) {
        int used=0; nexusfs_status_t s=bitmap_get(fs,b,&used); if(s!=NEXUSFS_OK)return s;
        if (!used) {
            if (run==0U) start=b;
            ++run;
            if (run==count) {
                s=bitmap_change(fs,start,count,1);
                if(s!=NEXUSFS_OK)return s;
                *first=start; return NEXUSFS_OK;
            }
        } else run=0;
    }
    return NEXUSFS_ERROR_NO_SPACE;
}
static int valid_name(const char *name)
{
    if (!name || !name[0] || name[0]=='/' || name[0]=='.') return 0;
    uint32_t n=0;
    while(name[n]) { if ((unsigned char)name[n]<' ' || name[n]=='/') return 0; if(++n>NEXUSFS_NAME_MAX)return 0; }
    return 1;
}
static nexusfs_status_t raw_inode_read(const nexusfs_block_device_t *d,const nexusfs_volume_info_t *v,uint64_t id,uint8_t out[NEXUSFS_INODE_SIZE])
{
    uint64_t byte=(id-1U)*NEXUSFS_INODE_SIZE;
    uint8_t block[NEXUSFS_BLOCK_SIZE];
    if(!d->read_block(d->context,v->inode_start+byte/NEXUSFS_BLOCK_SIZE,block))return NEXUSFS_ERROR_IO;
    bytes_copy(out,block+(uint32_t)(byte%NEXUSFS_BLOCK_SIZE),NEXUSFS_INODE_SIZE);
    return NEXUSFS_OK;
}

nexusfs_status_t nexusfs_disk_format(const nexusfs_block_device_t *device,
    uint64_t total_blocks, uint64_t inode_count)
{
    if (!device_valid(device) || !device->write_block || total_blocks!=device->block_count)
        return NEXUSFS_ERROR_INVALID_ARGUMENT;
    if (total_blocks<8U || inode_count<4U || inode_count>65536U)
        return NEXUSFS_ERROR_TOO_SMALL;
    uint64_t bitmap_blocks=ceil_div(total_blocks,BITS_PER_BLOCK);
    uint64_t inode_blocks=ceil_div(inode_count*NEXUSFS_INODE_SIZE,NEXUSFS_BLOCK_SIZE);
    uint64_t inode_start=1U+bitmap_blocks;
    uint64_t data_start=inode_start+inode_blocks;
    if (data_start>=total_blocks) return NEXUSFS_ERROR_TOO_SMALL;

    uint8_t block[NEXUSFS_BLOCK_SIZE];
    bytes_zero(block,NEXUSFS_BLOCK_SIZE);
    for(uint32_t i=0;i<8U;++i)block[i]=g_magic[i];
    put32(block+8,NEXUSFS_VERSION); put32(block+12,NEXUSFS_BLOCK_SIZE);
    put64(block+16,total_blocks); put64(block+24,1U); put64(block+32,bitmap_blocks);
    put64(block+40,inode_start); put64(block+48,inode_blocks);
    put64(block+56,data_start); put64(block+64,inode_count); put64(block+72,ROOT_ID);
    put32(block+SB_CRC_OFFSET,nexusfs_disk_crc32(block,SB_CRC_OFFSET));
    if(!device->write_block(device->context,0,block))return NEXUSFS_ERROR_IO;

    for(uint64_t i=0;i<bitmap_blocks;++i) {
        bytes_zero(block,NEXUSFS_BLOCK_SIZE);
        uint64_t first=i*BITS_PER_BLOCK;
        for(uint64_t bit=first;bit<first+BITS_PER_BLOCK && bit<data_start;++bit) {
            uint32_t byte=(uint32_t)((bit-first)/8U);
            block[byte]|=(uint8_t)(1U<<(bit&7U));
        }
        if(!device->write_block(device->context,1U+i,block))return NEXUSFS_ERROR_IO;
    }
    for(uint64_t i=0;i<inode_blocks;++i) {
        bytes_zero(block,NEXUSFS_BLOCK_SIZE);
        if(!device->write_block(device->context,inode_start+i,block))return NEXUSFS_ERROR_IO;
    }
    uint8_t root[NEXUSFS_INODE_SIZE];
    encode_inode(root,ROOT_ID,ROOT_ID,0,0,0,NEXUSFS_NODE_DIRECTORY,0U,"/");
    uint64_t byte=0;
    if(!device->read_block(device->context,inode_start,block))return NEXUSFS_ERROR_IO;
    bytes_copy(block+(uint32_t)byte,root,NEXUSFS_INODE_SIZE);
    if(!device->write_block(device->context,inode_start,block))return NEXUSFS_ERROR_IO;
    return NEXUSFS_OK;
}

nexusfs_status_t nexusfs_disk_mount(const nexusfs_block_device_t *device,nexusfs_volume_info_t *volume)
{
    if(!device_valid(device)||!volume)return NEXUSFS_ERROR_INVALID_ARGUMENT;
    uint8_t b[NEXUSFS_BLOCK_SIZE];
    if(!device->read_block(device->context,0,b))return NEXUSFS_ERROR_IO;
    for(uint32_t i=0;i<8U;++i)if(b[i]!=g_magic[i])return NEXUSFS_ERROR_BAD_MAGIC;
    uint32_t version=get32(b+8);
    if(version!=NEXUSFS_VERSION)return NEXUSFS_ERROR_UNSUPPORTED_VERSION;
    if(get32(b+12)!=NEXUSFS_BLOCK_SIZE||get32(b+SB_CRC_OFFSET)!=nexusfs_disk_crc32(b,SB_CRC_OFFSET))return NEXUSFS_ERROR_CORRUPT;
    uint64_t total=get64(b+16),bitmap_start=get64(b+24),bitmap_blocks=get64(b+32);
    uint64_t inode_start=get64(b+40),inode_blocks=get64(b+48),data_start=get64(b+56);
    uint64_t inode_count=get64(b+64),root=get64(b+72);
    if(total!=device->block_count||bitmap_start!=1U||bitmap_blocks==0U||inode_count<4U||
       inode_count>65536U||bitmap_blocks!=ceil_div(total,BITS_PER_BLOCK)||inode_blocks!=ceil_div(inode_count*NEXUSFS_INODE_SIZE,NEXUSFS_BLOCK_SIZE)||
       inode_start!=bitmap_start+bitmap_blocks||data_start!=inode_start+inode_blocks||
       data_start>=total||root!=ROOT_ID)return NEXUSFS_ERROR_CORRUPT;
    nexusfs_volume_info_t v={version,NEXUSFS_BLOCK_SIZE,total,bitmap_start,bitmap_blocks,inode_start,inode_blocks,data_start,inode_count,root};
    uint8_t inode[NEXUSFS_INODE_SIZE];nexusfs_node_info_t root_info;
    nexusfs_status_t s=raw_inode_read(device,&v,root,inode);if(s!=NEXUSFS_OK)return s;
    if(!decode_inode(inode,&root_info)||root_info.id!=ROOT_ID||root_info.parent_id!=ROOT_ID||
       root_info.type!=NEXUSFS_NODE_DIRECTORY||root_info.name[0]!='/'||root_info.size!=0U||root_info.first_block!=0U||root_info.block_count!=0U||root_info.data_crc32!=0U)return NEXUSFS_ERROR_CORRUPT;
    *volume=v;return NEXUSFS_OK;
}

nexusfs_status_t nexusfs_mount(nexusfs_t *fs,const nexusfs_block_device_t *device)
{
    if(!fs||!device)return NEXUSFS_ERROR_INVALID_ARGUMENT;
    fs->mounted=0;fs->device=device;
    nexusfs_status_t s=nexusfs_disk_mount(device,&fs->volume);
    if(s==NEXUSFS_OK)fs->mounted=1;
    return s;
}
nexusfs_status_t nexusfs_get_info(nexusfs_t *fs,uint64_t id,nexusfs_node_info_t *info)
{
    if(!fs||!fs->mounted||!info)return NEXUSFS_ERROR_INVALID_ARGUMENT;
    uint8_t b[NEXUSFS_INODE_SIZE];nexusfs_status_t s=inode_read(fs,id,b);if(s!=NEXUSFS_OK)return s;
    if(get64(b)==0U)return NEXUSFS_ERROR_NOT_FOUND;
    if(!decode_inode(b,info))return NEXUSFS_ERROR_CORRUPT;
    if(info->parent_id==0U||info->parent_id>fs->volume.inode_count)return NEXUSFS_ERROR_CORRUPT;
    if(info->type==NEXUSFS_NODE_DIRECTORY) {
        if(info->size!=0U||info->first_block!=0U||info->block_count!=0U||info->data_crc32!=0U)
            return NEXUSFS_ERROR_CORRUPT;
    } else {
        uint64_t expected=ceil_div(info->size,NEXUSFS_BLOCK_SIZE);
        if(info->block_count!=expected)return NEXUSFS_ERROR_CORRUPT;
        if(info->block_count==0U) {
            if(info->first_block!=0U||info->data_crc32!=0U)return NEXUSFS_ERROR_CORRUPT;
        } else {
            uint64_t end=info->first_block+info->block_count;
            if(end<info->first_block||info->first_block<fs->volume.data_start||
               end>fs->volume.total_blocks)return NEXUSFS_ERROR_CORRUPT;
        }
    }
    return NEXUSFS_OK;
}
nexusfs_status_t nexusfs_lookup(nexusfs_t *fs,uint64_t parent,const char *name,nexusfs_node_info_t *info)
{
    if(!fs||!fs->mounted||!valid_name(name)||!info)return NEXUSFS_ERROR_INVALID_ARGUMENT;
    nexusfs_node_info_t p;nexusfs_status_t s=nexusfs_get_info(fs,parent,&p);if(s!=NEXUSFS_OK)return s;
    if(p.type!=NEXUSFS_NODE_DIRECTORY)return NEXUSFS_ERROR_NOT_DIRECTORY;
    for(uint64_t id=2;id<=fs->volume.inode_count;++id){nexusfs_node_info_t n;s=nexusfs_get_info(fs,id,&n);
        if(s==NEXUSFS_OK&&n.parent_id==parent){uint32_t i=0;while(n.name[i]&&name[i]&&n.name[i]==name[i])++i;if(n.name[i]==0&&name[i]==0){*info=n;return NEXUSFS_OK;}}
        else if(s!=NEXUSFS_OK&&s!=NEXUSFS_ERROR_NOT_FOUND)return s;
    }
    return NEXUSFS_ERROR_NOT_FOUND;
}
nexusfs_status_t nexusfs_get_entry(nexusfs_t *fs,uint64_t parent,uint64_t ordinal,nexusfs_node_info_t *info)
{
    if(!fs||!fs->mounted||!info)return NEXUSFS_ERROR_INVALID_ARGUMENT;
    nexusfs_node_info_t p;nexusfs_status_t s=nexusfs_get_info(fs,parent,&p);if(s!=NEXUSFS_OK)return s;
    if(p.type!=NEXUSFS_NODE_DIRECTORY)return NEXUSFS_ERROR_NOT_DIRECTORY;
    uint64_t seen=0;
    for(uint64_t id=2;id<=fs->volume.inode_count;++id){nexusfs_node_info_t n;s=nexusfs_get_info(fs,id,&n);
        if(s==NEXUSFS_OK&&n.parent_id==parent){if(seen++==ordinal){*info=n;return NEXUSFS_OK;}}
        else if(s!=NEXUSFS_OK&&s!=NEXUSFS_ERROR_NOT_FOUND)return s;
    }
    return NEXUSFS_ERROR_NOT_FOUND;
}
nexusfs_status_t nexusfs_create(nexusfs_t *fs,uint64_t parent,const char *name,nexusfs_node_type_t type,uint64_t *node_id)
{
    if(!fs||!fs->mounted||!node_id||!valid_name(name)||(type!=NEXUSFS_NODE_FILE&&type!=NEXUSFS_NODE_DIRECTORY))return NEXUSFS_ERROR_INVALID_ARGUMENT;
    nexusfs_node_info_t p;nexusfs_status_t s=nexusfs_get_info(fs,parent,&p);if(s!=NEXUSFS_OK)return s;
    if(p.type!=NEXUSFS_NODE_DIRECTORY)return NEXUSFS_ERROR_NOT_DIRECTORY;
    nexusfs_node_info_t existing;nexusfs_status_t lookup_status=nexusfs_lookup(fs,parent,name,&existing);if(lookup_status==NEXUSFS_OK)return NEXUSFS_ERROR_EXISTS;if(lookup_status!=NEXUSFS_ERROR_NOT_FOUND)return lookup_status;
    uint64_t free_id=0;
    for(uint64_t id=2;id<=fs->volume.inode_count;++id){uint8_t raw[NEXUSFS_INODE_SIZE];s=inode_read(fs,id,raw);if(s!=NEXUSFS_OK)return s;if(get64(raw)==0U){free_id=id;break;}}
    if(!free_id)return NEXUSFS_ERROR_NO_SPACE;
    uint8_t raw[NEXUSFS_INODE_SIZE];encode_inode(raw,free_id,parent,0,0,0,(uint32_t)type,0U,name);
    s=inode_write(fs,free_id,raw);if(s==NEXUSFS_OK)*node_id=free_id;return s;
}
nexusfs_status_t nexusfs_write(nexusfs_t *fs,uint64_t id,const void *data,uint64_t size)
{
    if(!fs||!fs->mounted||(size>0U&&!data))return NEXUSFS_ERROR_INVALID_ARGUMENT;
    nexusfs_node_info_t old;nexusfs_status_t s=nexusfs_get_info(fs,id,&old);if(s!=NEXUSFS_OK)return s;
    if(old.type!=NEXUSFS_NODE_FILE)return NEXUSFS_ERROR_IS_DIRECTORY;
    uint64_t blocks=ceil_div(size,NEXUSFS_BLOCK_SIZE),first=0;
    uint32_t data_crc32=size==0U?0U:~crc32_update(0xFFFFFFFFU,(const uint8_t *)data,size);
    s=allocate_blocks(fs,blocks,&first);if(s!=NEXUSFS_OK)return s;
    const uint8_t *src=(const uint8_t *)data;
    for(uint64_t i=0;i<blocks;++i){uint8_t b[NEXUSFS_BLOCK_SIZE];bytes_zero(b,NEXUSFS_BLOCK_SIZE);
        uint64_t offset=i*NEXUSFS_BLOCK_SIZE;uint64_t remain=size-offset;uint32_t amount=(uint32_t)(remain>NEXUSFS_BLOCK_SIZE?NEXUSFS_BLOCK_SIZE:remain);
        for(uint32_t j=0;j<amount;++j)b[j]=src[offset+j];
        if(!fs->device->write_block(fs->device->context,first+i,b)){if(blocks)bitmap_change(fs,first,blocks,0);return NEXUSFS_ERROR_IO;}
    }
    uint8_t raw[NEXUSFS_INODE_SIZE];encode_inode(raw,id,old.parent_id,size,first,blocks,NEXUSFS_NODE_FILE,data_crc32,old.name);
    s=inode_write(fs,id,raw);
    if(s!=NEXUSFS_OK){if(blocks)bitmap_change(fs,first,blocks,0);return s;}
    if(old.block_count) return bitmap_change(fs,old.first_block,old.block_count,0);
    return NEXUSFS_OK;
}
static nexusfs_status_t verify_file_data(nexusfs_t *fs,const nexusfs_node_info_t *node)
{
    uint32_t crc=0xFFFFFFFFU;
    uint64_t remaining=node->size;
    uint8_t block[NEXUSFS_BLOCK_SIZE];
    for(uint64_t i=0;i<node->block_count;++i) {
        if(!fs->device->read_block(fs->device->context,node->first_block+i,block))
            return NEXUSFS_ERROR_IO;
        uint64_t amount=remaining>NEXUSFS_BLOCK_SIZE?NEXUSFS_BLOCK_SIZE:remaining;
        crc=crc32_update(crc,block,amount);
        remaining-=amount;
    }
    return (~crc==node->data_crc32)?NEXUSFS_OK:NEXUSFS_ERROR_CORRUPT;
}
nexusfs_status_t nexusfs_read(nexusfs_t *fs,uint64_t id,uint64_t offset,void *buffer,uint64_t size,uint64_t *bytes_read)
{
    if(!fs||!fs->mounted||!bytes_read||(size>0U&&!buffer))return NEXUSFS_ERROR_INVALID_ARGUMENT;
    *bytes_read=0;
    nexusfs_node_info_t n;
    nexusfs_status_t s=nexusfs_get_info(fs,id,&n);
    if(s!=NEXUSFS_OK)return s;
    if(n.type!=NEXUSFS_NODE_FILE)return NEXUSFS_ERROR_IS_DIRECTORY;
    s=verify_file_data(fs,&n);
    if(s!=NEXUSFS_OK)return s;
    if(offset>=n.size||size==0U)return NEXUSFS_OK;
    uint64_t amount=n.size-offset;
    if(amount>size)amount=size;
    uint8_t block[NEXUSFS_BLOCK_SIZE];
    uint8_t *out=(uint8_t *)buffer;
    for(uint64_t done=0;done<amount;) {
        uint64_t pos=offset+done;
        uint64_t block_index=pos/NEXUSFS_BLOCK_SIZE;
        uint32_t in_block=(uint32_t)(pos%NEXUSFS_BLOCK_SIZE);
        uint32_t take=(uint32_t)(NEXUSFS_BLOCK_SIZE-in_block);
        if((uint64_t)take>amount-done)take=(uint32_t)(amount-done);
        if(block_index>=n.block_count||
           !fs->device->read_block(fs->device->context,n.first_block+block_index,block))
            return NEXUSFS_ERROR_IO;
        for(uint32_t j=0;j<take;++j)out[done+j]=block[in_block+j];
        done+=take;
    }
    *bytes_read=amount;
    return NEXUSFS_OK;
}
nexusfs_status_t nexusfs_remove(nexusfs_t *fs,uint64_t id)
{
    if(!fs||!fs->mounted||id<=ROOT_ID||id>fs->volume.inode_count)return NEXUSFS_ERROR_INVALID_ARGUMENT;
    nexusfs_node_info_t n;nexusfs_status_t s=nexusfs_get_info(fs,id,&n);if(s!=NEXUSFS_OK)return s;
    if(n.type==NEXUSFS_NODE_DIRECTORY){for(uint64_t child=2;child<=fs->volume.inode_count;++child){nexusfs_node_info_t c;s=nexusfs_get_info(fs,child,&c);
        if(s==NEXUSFS_OK&&c.parent_id==id)return NEXUSFS_ERROR_DIRECTORY_NOT_EMPTY;
        if(s!=NEXUSFS_OK&&s!=NEXUSFS_ERROR_NOT_FOUND)return s;}}
    uint8_t empty[NEXUSFS_INODE_SIZE];bytes_zero(empty,sizeof(empty));
    s=inode_write(fs,id,empty);if(s!=NEXUSFS_OK)return s;
    if(n.block_count)return bitmap_change(fs,n.first_block,n.block_count,0);
    return NEXUSFS_OK;
}
