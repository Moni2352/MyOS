#include <shell.h>
#include <console.h>
#include <kstring.h>
#include <mem.h>
#include <pmm.h>
#include <heap.h>
#include <fs.h>
#include <stdbool.h>
#include <texteditor.h>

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

static void fail(const char *cmd, int err)
{
    console_write(cmd);
    console_write(": ");
    console_writeline(fs_strerror(err));
}

// Creates a file or directory from a path like "a/b/name".
static int make_node(const char *path, bool is_dir)
{
    struct node *dir;
    char name[FS_NAME_MAX + 1];

    int r = fs_split_path(path, &dir, name);
    if (r != FS_OK) return r;

    return fs_create(dir, name, is_dir, NULL);
}

static void cmd_pwd(int argc, char **argv)
{
    (void)argc; (void)argv;

    char path[FS_PATH_MAX];
    fs_path(fs_cwd(), path, sizeof path);
    console_writeline(path);
}

static void cmd_ls(int argc, char **argv)
{
    struct node *n = (argc > 1) ? fs_resolve(argv[1]) : fs_cwd();

    if (n == NULL) {
        fail("ls", FS_ERR_NOT_FOUND);
        return;
    }

    if (!n->is_dir) {                      // ls on a file: show just that file
        console_write(n->name);
        console_write("  (");
        console_write_dec(n->size);
        console_writeline(" bytes)");
        return;
    }

    for (struct node *c = n->children; c != NULL; c = c->next) {
        console_write(c->name);
        if (c->is_dir) {
            console_putc('/');
        } else {
            console_write("  (");
            console_write_dec(c->size);
            console_write(" bytes)");
        }
        console_putc('\n');
    }
}

static void cmd_cd(int argc, char **argv)
{
    struct node *n = (argc > 1) ? fs_resolve(argv[1]) : fs_root();

    if (n == NULL)    { fail("cd", FS_ERR_NOT_FOUND); return; }
    if (!n->is_dir)   { fail("cd", FS_ERR_NOT_DIR);   return; }

    fs_set_cwd(n);
}

void cmd_mkdir(int argc, char **argv)
{
    if (argc < 2) { console_writeline("usage: mkdir <path>"); return; }

    int r = make_node(argv[1], true);
    if (r != FS_OK) fail("mkdir", r);
}

static void cmd_touch(int argc, char **argv)
{
    if (argc < 2) { console_writeline("usage: touch <path>"); return; }

    if (fs_resolve(argv[1]) != NULL) return;   // already exists: nothing to do

    int r = make_node(argv[1], false);
    if (r != FS_OK) fail("touch", r);
}

static void cmd_rm(int argc, char **argv)
{
    if (argc < 2) { console_writeline("usage: rm <path>"); return; }

    struct node *n = fs_resolve(argv[1]);
    if (n == NULL) { fail("rm", FS_ERR_NOT_FOUND); return; }

    int r = fs_remove(n);
    if (r != FS_OK) fail("rm", r);
}

static void cmd_cat(int argc, char **argv)
{
    if (argc < 2) { console_writeline("usage: cat <path>"); return; }

    struct node *n = fs_resolve(argv[1]);
    if (n == NULL)  { fail("cat", FS_ERR_NOT_FOUND); return; }
    if (n->is_dir)  { fail("cat", FS_ERR_IS_DIR);    return; }

    for (size_t i = 0; i < n->size; i++) console_putc(n->data[i]);
}

// write <path> <text...>  replaces the file's contents (creates it if needed)
static void cmd_write(int argc, char **argv)
{
    if (argc < 3) { console_writeline("usage: write <path> <text...>"); return; }

    struct node *n = fs_resolve(argv[1]);

    if (n == NULL) {
        struct node *dir;
        char name[FS_NAME_MAX + 1];

        int r = fs_split_path(argv[1], &dir, name);
        if (r == FS_OK) r = fs_create(dir, name, false, &n);
        if (r != FS_OK) { fail("write", r); return; }
    }

    // Join the remaining words with single spaces and end with a newline.
    char text[FS_PATH_MAX + 2];
    size_t len = 0;

    for (int i = 2; i < argc; i++) {
        if (i > 2 && len < sizeof text - 2) text[len++] = ' ';
        for (const char *s = argv[i]; *s && len < sizeof text - 2; s++) {
            text[len++] = *s;
        }
    }
    text[len++] = '\n';

    int r = fs_write(n, text, len);
    if (r != FS_OK) fail("write", r);
}

static const struct command commands[] = {
    { "help",  "list commands",       cmd_help  },
    { "clear", "clear the screen",    cmd_clear },
    { "echo",  "print its arguments", cmd_echo  },
    { "memmap",  "print the memory map",        cmd_memmap  },
    { "meminfo", "show memory usage",           cmd_meminfo },
    { "memtest", "run allocator self-tests",    cmd_memtest },
    { "pwd",   "print the current directory",     cmd_pwd   },
    { "ls",    "list a directory",                cmd_ls    },
    { "cd",    "change directory",                cmd_cd    },
    { "mkdir", "create a directory",              cmd_mkdir },
    { "touch", "create an empty file",            cmd_touch },
    { "rm",    "remove a file or empty directory", cmd_rm   },
    { "cat",   "print a file",                    cmd_cat   },
    { "write", "write <path> <text>: set file contents", cmd_write },
    { "edit", "edit <path>: opens file in text editor", cmd_launchtexteditor },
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
    char path[FS_PATH_MAX];

    for (;;) {
        fs_path(fs_cwd(), path, sizeof path);
        console_write(path);
        console_write("> ");

        console_readline(line, sizeof line);
        run_command(line);
    }
}
