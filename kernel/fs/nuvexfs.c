#include <nuvex/nuvexfs.h>

typedef struct {
    uint32_t parent_id;
    nuvexfs_node_type_t type;
    uint32_t size;
    char name[NUVEXFS_NAME_MAX + 1U];
    uint8_t data[NUVEXFS_FILE_CAPACITY];
} nuvexfs_node_t;

static nuvexfs_node_t g_nodes[NUVEXFS_MAX_NODES];
static uint64_t g_magic;
static uint32_t g_version;

static uint32_t string_length(const char *text)
{
    uint32_t length = 0;
    if (text == 0) return NUVEXFS_NAME_MAX + 1U;
    while (length <= NUVEXFS_NAME_MAX && text[length] != '\0') ++length;
    return length;
}

static int strings_equal(const char *left, const char *right)
{
    uint32_t i = 0;
    if (left == 0 || right == 0) return 0;
    while (left[i] != '\0' && right[i] != '\0') {
        if (left[i] != right[i]) return 0;
        ++i;
    }
    return left[i] == right[i];
}

static int valid(void)
{
    return g_magic == NUVEXFS_MAGIC && g_version == NUVEXFS_VERSION;
}

static int valid_node(uint32_t id)
{
    return id < NUVEXFS_MAX_NODES && g_nodes[id].type != NUVEXFS_NODE_FREE;
}

static int find_child(uint32_t parent, const char *name)
{
    for (uint32_t i = 1; i < NUVEXFS_MAX_NODES; ++i) {
        if (g_nodes[i].type != NUVEXFS_NODE_FREE &&
            g_nodes[i].parent_id == parent && strings_equal(g_nodes[i].name, name))
            return (int)i;
    }
    return -1;
}

nuvexfs_status_t nuvexfs_init(void)
{
    for (uint32_t i = 0; i < NUVEXFS_MAX_NODES; ++i) {
        g_nodes[i].parent_id = 0;
        g_nodes[i].type = NUVEXFS_NODE_FREE;
        g_nodes[i].size = 0;
        g_nodes[i].name[0] = '\0';
    }
    g_nodes[0].parent_id = 0;
    g_nodes[0].type = NUVEXFS_NODE_DIRECTORY;
    g_nodes[0].name[0] = '/';
    g_nodes[0].name[1] = '\0';
    g_magic = NUVEXFS_MAGIC;
    g_version = NUVEXFS_VERSION;
    return NUVEXFS_OK;
}

nuvexfs_status_t nuvexfs_create(uint32_t parent, const char *name,
    nuvexfs_node_type_t type, uint32_t *created)
{
    if (!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
    if (!valid_node(parent) || name == 0 ||
        (type != NUVEXFS_NODE_FILE && type != NUVEXFS_NODE_DIRECTORY))
        return NUVEXFS_ERROR_INVALID_ARGUMENT;
    if (g_nodes[parent].type != NUVEXFS_NODE_DIRECTORY) return NUVEXFS_ERROR_NOT_DIRECTORY;

    uint32_t length = string_length(name);
    if (length == 0 || length > NUVEXFS_NAME_MAX || name[0] == '/' ||
        strings_equal(name, ".") || strings_equal(name, ".."))
        return NUVEXFS_ERROR_INVALID_ARGUMENT;
    for (uint32_t i = 0; i < length; ++i)
        if (name[i] == '/') return NUVEXFS_ERROR_INVALID_ARGUMENT;
    if (find_child(parent, name) >= 0) return NUVEXFS_ERROR_ALREADY_EXISTS;

    uint32_t id = NUVEXFS_MAX_NODES;
    for (uint32_t i = 1; i < NUVEXFS_MAX_NODES; ++i)
        if (g_nodes[i].type == NUVEXFS_NODE_FREE) { id = i; break; }
    if (id == NUVEXFS_MAX_NODES) return NUVEXFS_ERROR_NO_SPACE;

    g_nodes[id].parent_id = parent;
    g_nodes[id].type = type;
    g_nodes[id].size = 0;
    for (uint32_t i = 0; i <= length; ++i) g_nodes[id].name[i] = name[i];
    if (created != 0) *created = id;
    return NUVEXFS_OK;
}

nuvexfs_status_t nuvexfs_write(uint32_t id, uint32_t offset, const void *data, uint32_t size)
{
    if (!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
    if (!valid_node(id) || (data == 0 && size != 0)) return NUVEXFS_ERROR_INVALID_ARGUMENT;
    nuvexfs_node_t *node = &g_nodes[id];
    if (node->type == NUVEXFS_NODE_DIRECTORY) return NUVEXFS_ERROR_IS_DIRECTORY;
    if (offset > NUVEXFS_FILE_CAPACITY || size > NUVEXFS_FILE_CAPACITY - offset)
        return NUVEXFS_ERROR_TOO_LARGE;
    const uint8_t *source = (const uint8_t *)data;
    for (uint32_t i = 0; i < size; ++i) node->data[offset + i] = source[i];
    if (offset + size > node->size) node->size = offset + size;
    return NUVEXFS_OK;
}

nuvexfs_status_t nuvexfs_read(uint32_t id, uint32_t offset, void *buffer,
    uint32_t capacity, uint32_t *read_count)
{
    if (!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
    if (!valid_node(id) || (buffer == 0 && capacity != 0)) return NUVEXFS_ERROR_INVALID_ARGUMENT;
    const nuvexfs_node_t *node = &g_nodes[id];
    if (node->type == NUVEXFS_NODE_DIRECTORY) return NUVEXFS_ERROR_IS_DIRECTORY;
    if (read_count != 0) *read_count = 0;
    if (offset >= node->size || capacity == 0) return NUVEXFS_OK;
    uint32_t count = node->size - offset;
    if (count > capacity) count = capacity;
    uint8_t *destination = (uint8_t *)buffer;
    for (uint32_t i = 0; i < count; ++i) destination[i] = node->data[offset + i];
    if (read_count != 0) *read_count = count;
    return NUVEXFS_OK;
}

nuvexfs_status_t nuvexfs_remove(uint32_t id)
{
    if (!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
    if (id == NUVEXFS_ROOT_ID || !valid_node(id)) return NUVEXFS_ERROR_INVALID_ARGUMENT;
    for (uint32_t i = 1; i < NUVEXFS_MAX_NODES; ++i)
        if (g_nodes[i].type != NUVEXFS_NODE_FREE && g_nodes[i].parent_id == id)
            return NUVEXFS_ERROR_NOT_EMPTY;
    g_nodes[id].type = NUVEXFS_NODE_FREE;
    g_nodes[id].size = 0;
    g_nodes[id].parent_id = 0;
    g_nodes[id].name[0] = '\0';
    return NUVEXFS_OK;
}

nuvexfs_status_t nuvexfs_get_info(uint32_t id, nuvexfs_node_info_t *info)
{
    if (!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
    if (!valid_node(id) || info == 0) return NUVEXFS_ERROR_INVALID_ARGUMENT;
    info->id = id;
    info->parent_id = g_nodes[id].parent_id;
    info->type = g_nodes[id].type;
    info->size = g_nodes[id].size;
    for (uint32_t i = 0; i <= NUVEXFS_NAME_MAX; ++i) info->name[i] = g_nodes[id].name[i];
    return NUVEXFS_OK;
}

nuvexfs_status_t nuvexfs_check(uint32_t *active_nodes)
{
    if (!valid()) return NUVEXFS_ERROR_NOT_INITIALIZED;
    if (g_nodes[NUVEXFS_ROOT_ID].type != NUVEXFS_NODE_DIRECTORY ||
        g_nodes[NUVEXFS_ROOT_ID].parent_id != NUVEXFS_ROOT_ID ||
        !strings_equal(g_nodes[NUVEXFS_ROOT_ID].name, "/"))
        return NUVEXFS_ERROR_CORRUPT;

    uint32_t count = 1;
    for (uint32_t i = 1; i < NUVEXFS_MAX_NODES; ++i) {
        const nuvexfs_node_t *node = &g_nodes[i];
        if (node->type == NUVEXFS_NODE_FREE) continue;
        if (node->type != NUVEXFS_NODE_FILE && node->type != NUVEXFS_NODE_DIRECTORY)
            return NUVEXFS_ERROR_CORRUPT;
        uint32_t length = string_length(node->name);
        if (length == 0 || length > NUVEXFS_NAME_MAX ||
            node->size > NUVEXFS_FILE_CAPACITY ||
            (node->type == NUVEXFS_NODE_DIRECTORY && node->size != 0) ||
            node->parent_id >= NUVEXFS_MAX_NODES ||
            !valid_node(node->parent_id) ||
            g_nodes[node->parent_id].type != NUVEXFS_NODE_DIRECTORY)
            return NUVEXFS_ERROR_CORRUPT;
        if (node->name[0] == '/' || strings_equal(node->name, ".") ||
            strings_equal(node->name, ".."))
            return NUVEXFS_ERROR_CORRUPT;
        for (uint32_t c = 0; c < length; ++c)
            if (node->name[c] == '/') return NUVEXFS_ERROR_CORRUPT;
        if (find_child(node->parent_id, node->name) != (int)i)
            return NUVEXFS_ERROR_CORRUPT;

        uint32_t parent = node->parent_id;
        uint32_t depth = 0;
        while (parent != NUVEXFS_ROOT_ID && depth < NUVEXFS_MAX_NODES) {
            if (!valid_node(parent) || g_nodes[parent].type != NUVEXFS_NODE_DIRECTORY)
                return NUVEXFS_ERROR_CORRUPT;
            parent = g_nodes[parent].parent_id;
            ++depth;
        }
        if (parent != NUVEXFS_ROOT_ID) return NUVEXFS_ERROR_CORRUPT;
        ++count;
    }
    if (active_nodes != 0) *active_nodes = count;
    return NUVEXFS_OK;
}