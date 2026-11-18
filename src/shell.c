#include <shell.h>
#include <console.h>
#include <kstring.h>
#include <mem.h>
#include <pmm.h>
#include <heap.h>

#define MAX_ARGS 8

struct command {
    const char *name;
    const char *help;
    void (*fn)(int argc, char **argv);
};

static void cmd_help(int argc, char **argv);

static void cmd_clear(int argc, char **argv)
{
    (void)argc; (void)argv;
    console_clear();
}

static void cmd_echo(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (i > 1) console_putc(' ');
        console_write(argv[i]);
    }
    console_putc('\n');
}

static void cmd_memmap(int argc, char **argv)
{
    (void)argc; (void)argv;
    mem_print_map();
}

static void cmd_meminfo(int argc, char **argv)
{
    (void)argc; (void)argv;

    uint64_t total = pmm_total_pages();
    uint64_t free = pmm_free_pages();

    console_write("Pages: ");
    console_write_dec(free);
    console_write(" free of ");
    console_write_dec(total);
    console_write("  (");
    console_write_dec(free / 256);        // 256 pages of 4 KB = 1 MB
    console_write(" MB free of ");
    console_write_dec(total / 256);
    console_writeline(" MB)");

    console_write("Heap: ");
    console_write_dec(heap_used_bytes());
    console_write(" bytes used of ");
    console_write_dec(heap_total_bytes());
    console_putc('\n');
}

static void cmd_memtest(int argc, char **argv)
{
    (void)argc; (void)argv;

    uint64_t before = pmm_free_pages();

    // Page allocator: take three pages and touch them through the HHDM.
    uint64_t a = pmm_alloc_page();
    uint64_t b = pmm_alloc_page();
    uint64_t c = pmm_alloc_page();

    console_write("pages: ");
    console_write_hex(a); console_write(" ");
    console_write_hex(b); console_write(" ");
    console_write_hex(c); console_putc('\n');

    if (a == 0 || b == 0 || c == 0) {
        console_writeline("FAIL: allocation returned 0");
        return;
    }

    uint8_t *v = phys_to_virt(a);
    v[0] = 0xAB;
    v[PAGE_SIZE - 1] = 0xCD;
    console_writeline((v[0] == 0xAB && v[PAGE_SIZE - 1] == 0xCD)
                      ? "page read/write ok" : "FAIL: page read/write");

    console_write("free after alloc: ");
    console_write_dec(pmm_free_pages());
    console_putc('\n');

    pmm_free_page(a);
    pmm_free_page(b);
    pmm_free_page(c);

    console_writeline(pmm_free_pages() == before
                      ? "pages freed ok" : "FAIL: free count mismatch");

    // Heap.
    size_t heap_before = heap_used_bytes();
    uint8_t *p = kmalloc(100);
    uint8_t *q = kmalloc(5000);

    if (p == NULL || q == NULL) {
        console_writeline("FAIL: kmalloc returned NULL");
        return;
    }

    for (int i = 0; i < 100; i++) p[i] = (uint8_t)i;
    for (int i = 0; i < 5000; i++) q[i] = (uint8_t)(i * 3);

    bool ok = true;
    for (int i = 0; i < 100; i++) if (p[i] != (uint8_t)i) ok = false;
    for (int i = 0; i < 5000; i++) if (q[i] != (uint8_t)(i * 3)) ok = false;
    console_writeline(ok ? "heap read/write ok" : "FAIL: heap data corrupted");

    kfree(p);
    kfree(q);
    console_writeline(heap_used_bytes() == heap_before
                      ? "heap freed ok" : "FAIL: heap leak");
}

static const struct command commands[] = {
    { "help",  "list commands",       cmd_help  },
    { "clear", "clear the screen",    cmd_clear },
    { "echo",  "print its arguments", cmd_echo  },
    { "memmap",  "print the memory map",        cmd_memmap  },
    { "meminfo", "show memory usage",           cmd_meminfo },
    { "memtest", "run allocator self-tests",    cmd_memtest },
};

#define NUM_COMMANDS (sizeof commands / sizeof commands[0])

static void cmd_help(int argc, char **argv)
{
    (void)argc; (void)argv;
    for (size_t i = 0; i < NUM_COMMANDS; i++) {
        console_write(commands[i].name);
        console_write(" - ");
        console_writeline(commands[i].help);
    }
}

static void run_command(char *line)
{
    char *argv[MAX_ARGS];
    int argc = split_args(line, argv, MAX_ARGS);

    if (argc == 0) return;                       // empty line

    for (size_t i = 0; i < NUM_COMMANDS; i++) {
        if (kstrcmp(argv[0], commands[i].name) == 0) {
            commands[i].fn(argc, argv);
            return;
        }
    }

    console_write("unknown command: ");
    console_writeline(argv[0]);
}

void shell_run(void)
{
    char line[128];

    for (;;) {
        console_write("> ");
        console_readline(line, sizeof line);
        run_command(line);
    }
}