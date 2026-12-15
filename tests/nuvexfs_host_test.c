#include <stdio.h>
#include <string.h>
#include <nuvex/nuvexfs.h>

static int failures;
static void check(int condition, const char *name)
{
    if (condition) printf("PASS: %s\n", name);
    else { printf("FAIL: %s\n", name); ++failures; }
}

int main(void)
{
    uint32_t directory=0, file=0, active=0, read_count=0;
    char buffer[16]={0};
    static const char payload[]="hello NuvexFS";

    check(nuvexfs_init()==NUVEXFS_OK, "initialize");
    check(nuvexfs_check(&active)==NUVEXFS_OK && active==1U, "empty root integrity");
    check(nuvexfs_create(NUVEXFS_ROOT_ID,"system",NUVEXFS_NODE_DIRECTORY,&directory)==NUVEXFS_OK,
        "create directory");
    check(nuvexfs_create(directory,"hello.txt",NUVEXFS_NODE_FILE,&file)==NUVEXFS_OK,
        "create nested file");
    check(nuvexfs_write(file,0,payload,(uint32_t)sizeof(payload))==NUVEXFS_OK,
        "write file");
    check(nuvexfs_read(file,0,buffer,sizeof(buffer),&read_count)==NUVEXFS_OK &&
        read_count==sizeof(payload) && memcmp(buffer,payload,sizeof(payload))==0,
        "read and compare file");
    check(nuvexfs_check(&active)==NUVEXFS_OK && active==3U, "nested tree integrity");
    check(nuvexfs_create(directory,"hello.txt",NUVEXFS_NODE_FILE,0)==NUVEXFS_ERROR_ALREADY_EXISTS,
        "reject duplicate name");
    check(nuvexfs_create(directory,"bad/name",NUVEXFS_NODE_FILE,0)==NUVEXFS_ERROR_INVALID_ARGUMENT,
        "reject slash in name");
    check(nuvexfs_remove(directory)==NUVEXFS_ERROR_NOT_EMPTY, "protect non-empty directory");
    check(nuvexfs_remove(file)==NUVEXFS_OK, "remove file");
    check(nuvexfs_remove(directory)==NUVEXFS_OK, "remove empty directory");
    check(nuvexfs_check(&active)==NUVEXFS_OK && active==1U, "integrity after removal");
    check(nuvexfs_write(1U,NUVEXFS_FILE_CAPACITY-1U,payload,2U)==NUVEXFS_ERROR_INVALID_ARGUMENT,
        "reject write to free node");
    printf("NuvexFS host tests: %s (%d failures)\n", failures==0?"PASS":"FAIL", failures);
    return failures==0?0:1;
}