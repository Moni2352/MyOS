#pragma once
#include <stddef.h>
#include <stdbool.h>

#define FS_NAME_MAX 31      // longest name, not counting the '\0'
#define FS_PATH_MAX 128

struct node {
    char name[FS_NAME_MAX + 1];
    bool is_dir;
    struct node *parent;
    struct node *children;   // first child (directories only)
    struct node *next;       // next sibling
    char *data;              // file contents (files only), may be NULL
    size_t size;
};

// Error codes returned by the functions below (0 = success).
enum {
    FS_OK = 0,
    FS_ERR_EXISTS,
    FS_ERR_NOT_FOUND,
    FS_ERR_NOT_DIR,
    FS_ERR_IS_DIR,
    FS_ERR_NOT_EMPTY,
    FS_ERR_NAME,
    FS_ERR_NOMEM,
    FS_ERR_BUSY,
};

bool fs_init(void);

struct node *fs_root(void);
struct node *fs_cwd(void);
void         fs_set_cwd(struct node *dir);

// Finds a child of dir by name. Understands "." and "..".
struct node *fs_lookup(struct node *dir, const char *name);

// Turns "/a/b", "a/b", "..", etc. into a node, or NULL if it doesn't exist.
struct node *fs_resolve(const char *path);

// Splits "a/b/new" into the directory node for "a/b" and the name "new".
// name_out must hold FS_NAME_MAX + 1 bytes.
int fs_split_path(const char *path, struct node **dir_out, char *name_out);

int fs_create(struct node *dir, const char *name, bool is_dir, struct node **out);
int fs_remove(struct node *n);
int fs_write(struct node *file, const char *buf, size_t len);   // replaces contents

// Writes the absolute path of n into buf (always null-terminated).
void fs_path(struct node *n, char *buf, size_t max);

const char *fs_strerror(int err);