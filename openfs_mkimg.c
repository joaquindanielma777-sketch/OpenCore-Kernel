#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

// Estructura del superbloque
struct superblock {
    char signature[8];     // "OpenFS01"
    uint32_t total_blocks;
    uint32_t file_table_start;
    uint32_t data_start;
};

// Estructura de una entrada de archivo
struct file_entry {
    char name[32];
    uint32_t start_block;
    uint32_t size;
};

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Uso: %s <imagen_de_salida>\n", argv[0]);
        return 1;
    }

    FILE *img = fopen(argv[1], "wb");
    if (!img) {
        perror("No se pudo crear la imagen");
        return 1;
    }

    // 1. Escribir superbloque
    struct superblock sb = {
        .signature = "OpenFS01",
        .total_blocks = 16,
        .file_table_start = 1,
        .data_start = 3
    };
    fwrite(&sb, sizeof(struct superblock), 1, img);

    // 2. Tabla de archivos (por ahora, solo oshell.bin)
    struct file_entry files[1] = {0};
    strcpy(files[0].name, "oshell.bin");
    files[0].start_block = 3;
    files[0].size = 4096; // Tamaño fijo para pruebas
    fwrite(files, sizeof(struct file_entry), 1, img);

    // 3. Espacio para bloques de datos (por ahora vacío)
    unsigned char data_block[512] = {0};
    for (int i = 0; i < 16; i++) {
        fwrite(data_block, 512, 1, img);
    }

    fclose(img);
    printf("Imagen '%s' creada exitosamente.\n", argv[1]);
    return 0;
}
