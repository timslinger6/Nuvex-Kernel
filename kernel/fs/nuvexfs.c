#include <nuvex/nuvexfs.h>
typedef struct { uint32_t parent_id; nuvexfs_node_type_t type; uint32_t size; char name[NUVEXFS_NAME_MAX+1U]; uint8_t data[NUVEXFS_FILE_CAPACITY]; } nuvexfs_node_t;
static nuvexfs_node_t g_nodes[NUVEXFS_MAX_NODES];
static uint64_t g_magic;
static uint32_t g_version;
static uint32_t string_length(const char *s) { uint32_t n=0; while(s[n]!='\0' && n<=NUVEXFS_NAME_MAX) ++n; return n; }
static int strings_equal(const char *a,const char *b) { uint32_t i=0; while(a[i]!='\0' && b[i]!='\0') { if(a[i]!=b[i]) return 0; ++i; } return a[i]==b[i]; }
static int valid(void) { return g_magic==NUVEXFS_MAGIC && g_version==NUVEXFS_VERSION; }
static int valid_node(uint32_t id) { return id<NUVEXFS_MAX_NODES && g_nodes[id].type!=NUVEXFS_NODE_FREE; }
static int find_child(uint32_t parent,const char *name) { for(uint32_t i=1;i<NUVEXFS_MAX_NODES;++i) if(g_nodes[i].type!=NUVEXFS_NODE_FREE && g_nodes[i].parent_id==parent && strings_equal(g_nodes[i].name,name)) return (int)i; return -1; }
nuvexfs_status_t nuvexfs_init(void) {
 for(uint32_t i=0;i<NUVEXFS_MAX_NODES;++i) { g_nodes[i].parent_id=0; g_nodes[i].type=NUVEXFS_NODE_FREE; g_nodes[i].size=0; g_nodes[i].name[0]='\0'; }
 g_nodes[0].parent_id=0; g_nodes[0].type=NUVEXFS_NODE_DIRECTORY; g_nodes[0].name[0]='/'; g_nodes[0].name[1]='\0';
 g_magic=NUVEXFS_MAGIC; g_version=NUVEXFS_VERSION; return NUVEXFS_OK;
}
nuvexfs_status_t nuvexfs_create(uint32_t parent,const char *name,nuvexfs_node_type_t type,uint32_t *created) {
 if(!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
 if(!valid_node(parent)||name==0||(type!=NUVEXFS_NODE_FILE&&type!=NUVEXFS_NODE_DIRECTORY)) return NUVEXFS_ERROR_INVALID_ARGUMENT;
 if(g_nodes[parent].type!=NUVEXFS_NODE_DIRECTORY) return NUVEXFS_ERROR_NOT_DIRECTORY;
 uint32_t len=string_length(name);
 if(len==0||len>NUVEXFS_NAME_MAX||name[0]=='/'||strings_equal(name,".")||strings_equal(name,"..")) return NUVEXFS_ERROR_INVALID_ARGUMENT;
 if(find_child(parent,name)>=0) return NUVEXFS_ERROR_ALREADY_EXISTS;
 uint32_t id=NUVEXFS_MAX_NODES;
 for(uint32_t i=1;i<NUVEXFS_MAX_NODES;++i) if(g_nodes[i].type==NUVEXFS_NODE_FREE) { id=i; break; }
 if(id==NUVEXFS_MAX_NODES) return NUVEXFS_ERROR_NO_SPACE;
 g_nodes[id].parent_id=parent; g_nodes[id].type=type; g_nodes[id].size=0;
 for(uint32_t i=0;i<=len;++i) g_nodes[id].name[i]=name[i];
 if(created!=0) *created=id;
 return NUVEXFS_OK;
}
nuvexfs_status_t nuvexfs_write(uint32_t id,uint32_t offset,const void *data,uint32_t size) {
 if(!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
 if(!valid_node(id)||(data==0&&size!=0)) return NUVEXFS_ERROR_INVALID_ARGUMENT;
 nuvexfs_node_t *node=&g_nodes[id]; if(node->type==NUVEXFS_NODE_DIRECTORY) return NUVEXFS_ERROR_IS_DIRECTORY;
 if(offset>NUVEXFS_FILE_CAPACITY||size>NUVEXFS_FILE_CAPACITY-offset) return NUVEXFS_ERROR_TOO_LARGE;
 const uint8_t *src=(const uint8_t *)data; for(uint32_t i=0;i<size;++i) node->data[offset+i]=src[i];
 if(offset+size>node->size) node->size=offset+size; return NUVEXFS_OK;
}
nuvexfs_status_t nuvexfs_read(uint32_t id,uint32_t offset,void *buffer,uint32_t capacity,uint32_t *read_count) {
 if(!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
 if(!valid_node(id)||buffer==0) return NUVEXFS_ERROR_INVALID_ARGUMENT;
 const nuvexfs_node_t *node=&g_nodes[id]; if(node->type==NUVEXFS_NODE_DIRECTORY) return NUVEXFS_ERROR_IS_DIRECTORY;
 if(read_count!=0) *read_count=0; if(offset>=node->size) return NUVEXFS_OK;
 uint32_t count=node->size-offset; if(count>capacity) count=capacity;
 uint8_t *dst=(uint8_t *)buffer; for(uint32_t i=0;i<count;++i) dst[i]=node->data[offset+i];
 if(read_count!=0) *read_count=count; return NUVEXFS_OK;
}
nuvexfs_status_t nuvexfs_remove(uint32_t id) {
 if(!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
 if(id==NUVEXFS_ROOT_ID||!valid_node(id)) return NUVEXFS_ERROR_INVALID_ARGUMENT;
 for(uint32_t i=1;i<NUVEXFS_MAX_NODES;++i) if(g_nodes[i].type!=NUVEXFS_NODE_FREE&&g_nodes[i].parent_id==id) return NUVEXFS_ERROR_NOT_EMPTY;
 g_nodes[id].type=NUVEXFS_NODE_FREE; g_nodes[id].size=0; g_nodes[id].name[0]='\0'; return NUVEXFS_OK;
}
nuvexfs_status_t nuvexfs_get_info(uint32_t id,nuvexfs_node_info_t *info) {
 if(!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
 if(!valid_node(id)||info==0) return NUVEXFS_ERROR_INVALID_ARGUMENT;
 info->id=id; info->parent_id=g_nodes[id].parent_id; info->type=g_nodes[id].type; info->size=g_nodes[id].size;
 for(uint32_t i=0;i<=NUVEXFS_NAME_MAX;++i) info->name[i]=g_nodes[id].name[i]; return NUVEXFS_OK;
}