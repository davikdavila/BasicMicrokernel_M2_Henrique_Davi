#include <stdio.h>
#include <stdint.h>
#include "fs.h"

static void print_result(const char *label, int value)
{
    printf("%s%d\n", label, value);
}

int main(void)
{
    const char msg[22] = "Sistemas Operacionais";
    const char extra_msg[21] = "Arquivo em subpasta";
    const char update_msg[12] = "Editado M3";
    char buffer[64];
    int fd;
    int old_cluster;
    int new_cluster;
    int bytes;
    int ret;

    for (int i = 0; i < 64; i++) {
        buffer[i] = '\0';
    }

    puts("=== TESTES ===");

    print_result("fs_init: ", fs_init());

    puts("\n[Obrigatorio]");
    print_result("fs_create notas.txt: ", fs_create("notas.txt"));

    fd = fs_open("notas.txt");
    print_result("fs_open notas.txt: ", fd);

    bytes = fs_write(fd, msg, 22);
    print_result("fs_write notas.txt: ", bytes);

    bytes = fs_read(fd, buffer, 22);
    buffer[22] = '\0';
    print_result("fs_read notas.txt: ", bytes);
    printf("conteudo notas.txt: %s\n", buffer);
    printf("tamanho notas.txt: %u\n", fs_debug_file_size("notas.txt"));

    old_cluster = fs_debug_first_cluster("notas.txt");
    printf("cluster antigo: %d\n", old_cluster);

    print_result("fs_close notas.txt: ", fs_close(fd));
    print_result("fs_delete notas.txt: ", fs_delete("notas.txt"));

    print_result("fs_create novo.txt: ", fs_create("novo.txt"));
    new_cluster = fs_debug_first_cluster("novo.txt");
    printf("cluster novo: %d\n", new_cluster);
    printf("reutilizou: %s\n", old_cluster == new_cluster ? "sim" : "nao");

    puts("\n[Extra 1 - multiplos diretorios]");
    print_result("fs_mkdir /docs: ", fs_mkdir("/docs"));
    print_result("fs_mkdir /docs/m3: ", fs_mkdir("/docs/m3"));
    print_result("fs_create /docs/m3/extra.txt: ", fs_create("/docs/m3/extra.txt"));

    fd = fs_open("/docs/m3/extra.txt");
    print_result("fs_open /docs/m3/extra.txt: ", fd);
    print_result("fs_write /docs/m3/extra.txt: ", fs_write(fd, extra_msg, 21));

    for (int i = 0; i < 64; i++) {
        buffer[i] = '\0';
    }
    print_result("fs_read /docs/m3/extra.txt: ", fs_read(fd, buffer, 21));
    buffer[21] = '\0';
    printf("conteudo extra.txt: %s\n", buffer);
    print_result("fs_close /docs/m3/extra.txt: ", fs_close(fd));

    puts("\n[Extra 2 - timestamps]");
    printf("created extra.txt: %u\n", fs_get_created_at("/docs/m3/extra.txt"));
    printf("modified extra.txt: %u\n", fs_get_modified_at("/docs/m3/extra.txt"));
    printf("accessed extra.txt: %u\n", fs_get_accessed_at("/docs/m3/extra.txt"));

    puts("\n[Extra 3 - atributos]");
    print_result("fs_set_attr readonly+hidden: ", fs_set_attr("/docs/m3/extra.txt", FS_ATTR_READONLY | FS_ATTR_HIDDEN));
    printf("atributos extra.txt: %d\n", fs_get_attr("/docs/m3/extra.txt"));

    fd = fs_open("/docs/m3/extra.txt");
    ret = fs_write(fd, update_msg, 10);
    printf("write com readonly: %d (%s)\n", ret, ret < 0 ? "bloqueado");
    fs_close(fd);

    print_result("fs_set_attr hidden apenas: ", fs_set_attr("/docs/m3/extra.txt", FS_ATTR_HIDDEN));
    fd = fs_open("/docs/m3/extra.txt");
    ret = fs_write(fd, update_msg, 10);
    printf("write sem readonly: %d (%s)\n", ret, ret >= 0 ? "liberado");
    fs_close(fd);

    printf("created final: %u\n", fs_get_created_at("/docs/m3/extra.txt"));
    printf("modified final: %u\n", fs_get_modified_at("/docs/m3/extra.txt"));
    printf("accessed final: %u\n", fs_get_accessed_at("/docs/m3/extra.txt"));
    printf("clusters livres: %u\n", fs_debug_free_clusters());

    return 0;
}
