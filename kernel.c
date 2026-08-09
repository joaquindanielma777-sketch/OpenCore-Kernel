#include <stdint.h>

// ================== ESTRUCTURAS ELF ==================

struct elfhdr {
    unsigned char e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

struct elf_proghdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
};

// ================== PUERTOS ==================

unsigned char inb(unsigned short port) {
    unsigned char result;
    asm volatile("inb %1, %0" : "=a"(result) : "d"(port));
    return result;
}

void outb(unsigned short port, unsigned char data) {
    asm volatile("outb %0, %1" : : "a"(data), "d"(port));
}

// ================== VIDEO ==================

void video_write_string(const char *str, uint8_t color) {
    char *video = (char*) 0xB8000;
    int i = 0;
    while (str[i]) {
        video[i*2] = str[i];
        video[i*2+1] = color;
        i++;
    }
}

void draw_char(char c, int x, int y, unsigned char color) {
    char *video = (char*) 0xB8000;
    int offset = (y * 80 + x) * 2;
    video[offset] = c;
    video[offset + 1] = color;
}

void clear_screen() {
    for (int i = 0; i < 80 * 25; i++) {
        char *video = (char*) 0xB8000;
        video[i*2] = ' ';
        video[i*2+1] = 0x07;
    }
}

// ================== CURSOR DE HARDWARE ==================

void move_cursor(int x, int y) {
    int pos = y * 80 + x;
    outb(0x3D4, 0x0F);
    outb(0x3D5, (unsigned char)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (unsigned char)((pos >> 8) & 0xFF));
}

void disable_cursor() {
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x20);
}

void enable_cursor() {
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x0E);
}

// ================== TECLADO ==================

#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_STATUS_PORT 0x64

#define KEY_BUFFER_SIZE 128
char key_buffer[KEY_BUFFER_SIZE];
int key_buffer_index = 0;

unsigned char read_keyboard() {
    while ((inb(KEYBOARD_STATUS_PORT) & 0x01) == 0);
    return inb(KEYBOARD_DATA_PORT);
}

void keyboard_handler() {
    unsigned char scancode = read_keyboard();
    if (scancode < 0x80) {
        char ascii = 0;

        switch (scancode) {
            case 0x02: ascii = '1'; break;
            case 0x03: ascii = '2'; break;
            case 0x04: ascii = '3'; break;
            case 0x05: ascii = '4'; break;
            case 0x06: ascii = '5'; break;
            case 0x07: ascii = '6'; break;
            case 0x08: ascii = '7'; break;
            case 0x09: ascii = '8'; break;
            case 0x0A: ascii = '9'; break;
            case 0x0B: ascii = '0'; break;

            case 0x10: ascii = 'q'; break;
            case 0x11: ascii = 'w'; break;
            case 0x12: ascii = 'e'; break;
            case 0x13: ascii = 'r'; break;
            case 0x14: ascii = 't'; break;
            case 0x15: ascii = 'y'; break;
            case 0x16: ascii = 'u'; break;
            case 0x17: ascii = 'i'; break;
            case 0x18: ascii = 'o'; break;
            case 0x19: ascii = 'p'; break;

            case 0x1E: ascii = 'a'; break;
            case 0x1F: ascii = 's'; break;
            case 0x20: ascii = 'd'; break;
            case 0x21: ascii = 'f'; break;
            case 0x22: ascii = 'g'; break;
            case 0x23: ascii = 'h'; break;
            case 0x24: ascii = 'j'; break;
            case 0x25: ascii = 'k'; break;
            case 0x26: ascii = 'l'; break;

            case 0x2C: ascii = 'z'; break;
            case 0x2D: ascii = 'x'; break;
            case 0x2E: ascii = 'c'; break;
            case 0x2F: ascii = 'v'; break;
            case 0x30: ascii = 'b'; break;
            case 0x31: ascii = 'n'; break;
            case 0x32: ascii = 'm'; break;

            case 0x1C: ascii = '\n'; break;
            case 0x39: ascii = ' '; break;
            case 0x0E: ascii = '\b'; break;
            case 0x01: ascii = 0x1B; break; // ESC
        }

        if (ascii != 0 && key_buffer_index < KEY_BUFFER_SIZE - 1) {
            key_buffer[key_buffer_index++] = ascii;
        }
    }
}

void init_keyboard() {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    outb(0x21, 0xFD);
    outb(0xA1, 0xFF);
    asm volatile("sti");
}

// ================== IDT ==================

struct idt_entry {
    uint16_t base_low;
    uint16_t selector;
    uint8_t zero;
    uint8_t flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

struct idt_entry idt[256];
struct idt_ptr idtp;

extern void load_idt(uint32_t);
extern void keyboard_handler_wrapper();

void idt_set_gate(uint8_t num, uint32_t base, uint16_t selector, uint8_t flags) {
    idt[num].base_low = base & 0xFFFF;
    idt[num].base_high = (base >> 16) & 0xFFFF;
    idt[num].selector = selector;
    idt[num].zero = 0;
    idt[num].flags = flags;
}

void init_idt() {
    idtp.limit = sizeof(struct idt_entry) * 256 - 1;
    idtp.base = (uint32_t)&idt;

    for (int i = 0; i < 256; i++) {
        idt_set_gate(i, 0, 0, 0);
    }

    uint32_t handler_addr = (uint32_t)keyboard_handler_wrapper;
    idt_set_gate(33, handler_addr, 0x08, 0x8E);

    load_idt((uint32_t)&idtp);
}

// ================== CARGADOR ELF ==================

void load_elf(unsigned char *file_data) {
    struct elfhdr *header = (struct elfhdr*) file_data;

    if (header->e_ident[0] != 0x7F ||
        header->e_ident[1] != 'E' ||
        header->e_ident[2] != 'L' ||
        header->e_ident[3] != 'F') {
        video_write_string("Not an ELF file!", 0x04);
        return;
    }

    struct elf_proghdr *phdr = (struct elf_proghdr*)(file_data + header->e_phoff);

    for (int i = 0; i < header->e_phnum; i++) {
        if (phdr[i].p_type == 1) {
            unsigned char *src = file_data + phdr[i].p_offset;
            unsigned char *dst = (unsigned char*) phdr[i].p_vaddr;
            for (uint64_t j = 0; j < phdr[i].p_filesz; j++) {
                dst[j] = src[j];
            }
        }
    }

    void (*entry)() = (void*) header->e_entry;
    video_write_string("Jumping to entry point...\n", 0x02);
    entry();
}

// ================== EDITOR FEATHER ==================

#define FEATHER_MAX_LINES 24
#define FEATHER_MAX_COLS 80

char feather_buffer[FEATHER_MAX_LINES][FEATHER_MAX_COLS];
int feather_cursor_x = 0;
int feather_cursor_y = 0;
int feather_line_count = 1;

void feather_draw_status() {
    video_write_string("  Feather Editor - ESC:salir  Ctrl+O:guardar", 0x07);
}

void feather_draw_line(int line) {
    if (line < 0 || line >= FEATHER_MAX_LINES) return;
    for (int x = 0; x < FEATHER_MAX_COLS; x++) {
        char c = feather_buffer[line][x];
        if (c == '\0') c = ' ';
        draw_char(c, x, line, 0x07);
    }
}

void feather_draw_buffer() {
    for (int y = 0; y < feather_line_count && y < FEATHER_MAX_LINES; y++) {
        feather_draw_line(y);
    }
    for (int y = feather_line_count; y < FEATHER_MAX_LINES; y++) {
        for (int x = 0; x < FEATHER_MAX_COLS; x++) {
            draw_char(' ', x, y, 0x07);
        }
    }
    feather_draw_status();
    move_cursor(feather_cursor_x, feather_cursor_y);
}

void feather_save_file() {
    clear_screen();
    video_write_string("Guardar archivo\n", 0x0F);
    video_write_string("Nombre del archivo: ", 0x07);
    
    char filename[64];
    int idx = 0;
    int x = 20, y = 1;
    move_cursor(x, y);
    
    while (1) {
        if (key_buffer_index > 0) {
            char c = key_buffer[0];
            for (int i = 0; i < key_buffer_index - 1; i++) {
                key_buffer[i] = key_buffer[i + 1];
            }
            key_buffer_index--;
            
            if (c == '\n') {
                filename[idx] = '\0';
                break;
            } else if (c == '\b' && idx > 0) {
                idx--;
                x--;
                draw_char(' ', x, y, 0x07);
                move_cursor(x, y);
            } else if (c >= ' ' && c <= '~' && idx < 63) {
                filename[idx++] = c;
                draw_char(c, x, y, 0x07);
                x++;
                move_cursor(x, y);
            }
        }
    }
    
    video_write_string("\nFormato (txt, c, asm): ", 0x07);
    char format[16];
    idx = 0;
    x = 24;
    y = 2;
    move_cursor(x, y);
    
    while (1) {
        if (key_buffer_index > 0) {
            char c = key_buffer[0];
            for (int i = 0; i < key_buffer_index - 1; i++) {
                key_buffer[i] = key_buffer[i + 1];
            }
            key_buffer_index--;
            
            if (c == '\n') {
                format[idx] = '\0';
                break;
            } else if (c == '\b' && idx > 0) {
                idx--;
                x--;
                draw_char(' ', x, y, 0x07);
                move_cursor(x, y);
            } else if (c >= ' ' && c <= '~' && idx < 15) {
                format[idx++] = c;
                draw_char(c, x, y, 0x07);
                x++;
                move_cursor(x, y);
            }
        }
    }
    
    video_write_string("\nGuardando en /home/user/...\n", 0x07);
    video_write_string("Archivo guardado: ", 0x0A);
    video_write_string(filename, 0x0A);
    video_write_string(".", 0x0A);
    video_write_string(format, 0x0A);
    video_write_string("\nPresiona ESC para continuar.", 0x07);
    
    while (1) {
        if (key_buffer_index > 0) {
            char c = key_buffer[0];
            for (int i = 0; i < key_buffer_index - 1; i++) {
                key_buffer[i] = key_buffer[i + 1];
            }
            key_buffer_index--;
            if (c == 0x1B) {
                break;
            }
        }
    }
    clear_screen();
    feather_draw_buffer();
}

void feather_editor() {
    for (int i = 0; i < FEATHER_MAX_LINES; i++) {
        for (int j = 0; j < FEATHER_MAX_COLS; j++) {
            feather_buffer[i][j] = '\0';
        }
    }
    
    feather_cursor_x = 0;
    feather_cursor_y = 0;
    feather_line_count = 1;
    
    clear_screen();
    feather_draw_buffer();
    move_cursor(feather_cursor_x, feather_cursor_y);
    
    int running = 1;
    
    while (running) {
        if (key_buffer_index > 0) {
            char c = key_buffer[0];
            for (int i = 0; i < key_buffer_index - 1; i++) {
                key_buffer[i] = key_buffer[i + 1];
            }
            key_buffer_index--;
            
            if (c == 0x1B) {
                running = 0;
                break;
            } else if (c == 0x0F) {
                feather_save_file();
                move_cursor(feather_cursor_x, feather_cursor_y);
                continue;
            } else if (c == '\n') {
                if (feather_line_count < FEATHER_MAX_LINES) {
                    feather_line_count++;
                    feather_cursor_y++;
                    feather_cursor_x = 0;
                }
                move_cursor(feather_cursor_x, feather_cursor_y);
            } else if (c == '\b') {
                if (feather_cursor_x > 0) {
                    feather_cursor_x--;
                    feather_buffer[feather_cursor_y][feather_cursor_x] = '\0';
                } else if (feather_cursor_y > 0) {
                    feather_cursor_y--;
                    feather_cursor_x = FEATHER_MAX_COLS - 1;
                    feather_buffer[feather_cursor_y][feather_cursor_x] = '\0';
                }
                feather_draw_line(feather_cursor_y);
                move_cursor(feather_cursor_x, feather_cursor_y);
            } else if (c >= ' ' && c <= '~') {
                feather_buffer[feather_cursor_y][feather_cursor_x] = c;
                feather_draw_line(feather_cursor_y);
                feather_cursor_x++;
                if (feather_cursor_x >= FEATHER_MAX_COLS) {
                    feather_cursor_x = 0;
                    if (feather_cursor_y < FEATHER_MAX_LINES - 1) {
                        feather_cursor_y++;
                        if (feather_cursor_y >= feather_line_count) {
                            feather_line_count++;
                        }
                    }
                }
                move_cursor(feather_cursor_x, feather_cursor_y);
            }
        }
    }
    
    clear_screen();
    video_write_string("Editor cerrado.\n", 0x07);
}

// ================== COMANDOS ==================

void cmd_help() {
    video_write_string("Comandos disponibles:\n", 0x07);
    video_write_string("  help   - Muestra esta ayuda\n", 0x07);
    video_write_string("  clear  - Limpia la pantalla\n", 0x07);
    video_write_string("  doey   - Sistema de permisos\n", 0x07);
    video_write_string("  feather - Editor de texto\n", 0x07);
    video_write_string("  boxie  - Gestor de archivos (simulado)\n", 0x07);
    video_write_string("  sdisk  - Muestra discos y espacio en bytes\n", 0x07);
    video_write_string("  exit   - Termina el shell\n", 0x07);
}

void cmd_clear() {
    clear_screen();
}

void cmd_doey() {
    video_write_string("doey: Sistema de permisos (simulado)\n", 0x0A);
    video_write_string("  Permisos: usuario actual: root\n", 0x07);
}

void cmd_feather() {
    feather_editor();
}

void cmd_boxie() {
    video_write_string("Boxie: Gestor de archivos (beta)\n", 0x0F);
    video_write_string("  Archivos en el sistema:\n", 0x07);
    video_write_string("  - oshell.bin\n", 0x07);
    video_write_string("  - kernel.bin\n", 0x07);
}

void cmd_sdisk() {
    video_write_string("sdisk: Informaci�n de discos\n", 0x0F);
    video_write_string("  Disco 1: 512 MB (512,000,000 bytes)\n", 0x07);
    video_write_string("  Disco 2: 2048 MB (2,048,000,000 bytes)\n", 0x07);
    video_write_string("  Disco 3: 8192 MB (8,192,000,000 bytes)\n", 0x07);
    video_write_string("  Espacio total: 10,752 MB\n", 0x07);
}

// ================== SHELL ==================

void shell() {
    char command[64];
    int cmd_index = 0;
    int x = 2, y = 1;
    
    clear_screen();
    video_write_string("OpenTinyOS v0.1 - Shell\n", 0x0F);
    video_write_string("Escribe 'help' para comandos.\n", 0x07);
    
    while (1) {
        draw_char('>', 0, y, 0x0F);
        draw_char(' ', 1, y, 0x0F);
        x = 2;
        cmd_index = 0;
        move_cursor(x, y);
        
        while (1) {
            if (key_buffer_index > 0) {
                char c = key_buffer[0];
                for (int i = 0; i < key_buffer_index - 1; i++) {
                    key_buffer[i] = key_buffer[i + 1];
                }
                key_buffer_index--;
                
                if (c == '\n') {
                    command[cmd_index] = '\0';
                    break;
                } else if (c == '\b' && cmd_index > 0) {
                    cmd_index--;
                    x--;
                    draw_char(' ', x, y, 0x07);
                    move_cursor(x, y);
                } else if (c >= ' ' && cmd_index < 63) {
                    command[cmd_index++] = c;
                    draw_char(c, x, y, 0x07);
                    x++;
                    move_cursor(x, y);
                }
            }
        }
        
        if (cmd_index > 0) {
            if (command[0] == 'h' && command[1] == 'e' && command[2] == 'l' && command[3] == 'p') {
                cmd_help();
            } else if (command[0] == 'c' && command[1] == 'l' && command[2] == 'e' && command[3] == 'a' && command[4] == 'r') {
                cmd_clear();
            } else if (command[0] == 'd' && command[1] == 'o' && command[2] == 'e' && command[3] == 'y') {
                cmd_doey();
            } else if (command[0] == 'f' && command[1] == 'e' && command[2] == 'a' && command[3] == 't' && command[4] == 'h' && command[5] == 'e' && command[6] == 'r') {
                cmd_feather();
            } else if (command[0] == 'b' && command[1] == 'o' && command[2] == 'x' && command[3] == 'i' && command[4] == 'e') {
                cmd_boxie();
            } else if (command[0] == 's' && command[1] == 'd' && command[2] == 'i' && command[3] == 's' && command[4] == 'k') {
                cmd_sdisk();
            } else if (command[0] == 'e' && command[1] == 'x' && command[2] == 'i' && command[3] == 't') {
                video_write_string("Saliendo del shell...\n", 0x04);
                while(1);
            } else {
                video_write_string("Comando no reconocido: ", 0x04);
                video_write_string(command, 0x04);
                video_write_string("\n", 0x04);
            }
        }
        
        key_buffer_index = 0;
        y++;
        if (y >= 24) {
            clear_screen();
            y = 0;
        }
        move_cursor(0, y);
    }
}

// ================== KERNEL PRINCIPAL ==================

void kmain() {
    clear_screen();
    video_write_string("OpenCore Kernel v0.3 - OpenTinyOS\n", 0x07);
    video_write_string("Cargando shell...\n", 0x07);
    
    init_keyboard();
    init_idt();
    enable_cursor();
    
    shell();
    
    while(1);
}
