#ifndef NUVEX_NUVEXFS_H
#define NUVEX_NUVEXFS_H
#include <stdint.h>
#define NUVEXFS_MAGIC UINT64_C(0x4E55564558465331)
#define NUVEXFS_VERSION 1U
#define NUVEXFS_MAX_NODES 32U
#define NUVEXFS_NAME_MAX 31U
#define NUVEXFS_FILE_CAPACITY 2048U
#define NUVEXFS_ROOT_ID 0U
typedef enum {
 NUVEXFS_OK = 0, NUVEXFS_ERROR_NOT_INITIALIZED, NUVEXFS_ERROR_INVALID_ARGUMENT,
 NUVEXFS_ERROR_NOT_FOUND, NUVEXFS_ERROR_ALREADY_EXISTS, NUVEXFS_ERROR_NO_SPACE,
 NUVEXFS_ERROR_IS_DIRECTORY, NUVEXFS_ERROR_NOT_DIRECTORY, NUVEXFS_ERROR_TOO_LARGE,
 NUVEXFS_ERROR_NOT_EMPTY, NUVEXFS_ERROR_CORRUPT
} nuvexfs_status_t;
typedef enum { NUVEXFS_NODE_FREE=0, NUVEXFS_NODE_FILE=1, NUVEXFS_NODE_DIRECTORY=2 } nuvexfs_node_type_t;
typedef struct { uint32_t id; uint32_t parent_id; nuvexfs_node_type_t type; uint32_t size; char name[NUVEXFS_NAME_MAX+1U]; } nuvexfs_node_info_t;
nuvexfs_status_t nuvexfs_init(void);
nuvexfs_status_t nuvexfs_create(uint32_t parent_id,const char *name,nuvexfs_node_type_t type,uint32_t *created_id);
nuvexfs_status_t nuvexfs_write(uint32_t node_id,uint32_t offset,const void *data,uint32_t size);
nuvexfs_status_t nuvexfs_read(uint32_t node_id,uint32_t offset,void *buffer,uint32_t capacity,uint32_t *bytes_read);
nuvexfs_status_t nuvexfs_remove(uint32_t node_id);
nuvexfs_status_t nuvexfs_get_info(uint32_t node_id,nuvexfs_node_info_t *info);
nuvexfs_status_t nuvexfs_check(uint32_t *active_nodes);
#endif