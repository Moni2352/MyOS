#include <fs.h>
#include <heap.h>
#include <kstring.h>
#include <stdint.h>

static struct node *root = NULL;
static struct node *cwd = NULL;

static bool valid_name(const char *name)
{
    size_t len = kstrlen(name);

    if (len == 0 || len > FS_NAME_MAX) return false;
    if (kstrcmp(name, ".") == 0 || kstrcmp(name, "..") == 0) return false;

    for (size_t i = 0; i < len; i++) {
        if (name[i] == '/') return false;
    }
    return true;
}

bool fs_init(void)
{
    root = kzalloc(sizeof(struct node));
    if (root == NULL) return false;

    root->name[0] = '/';
    root->name[1] = '\0';
    root->is_dir = true;
    root->parent = NULL;

    cwd = root;
    return true;
}

struct node *fs_root(void) { return root; }
struct node *fs_cwd(void)  { return cwd; }

void fs_set_cwd(struct node *dir)
{
    if (dir != NULL && dir->is_dir) cwd = dir;
}

struct node *fs_lookup(struct node *dir, const char *name)
{
    if (dir == NULL || !dir->is_dir) return NULL;

    if (kstrcmp(name, ".") == 0)  return dir;
    if (kstrcmp(name, "..") == 0) return dir->parent ? dir->parent : dir;

    for (struct node *c = dir->children; c != NULL; c = c->next) {
        if (kstrcmp(c->name, name) == 0) return c;
    }
    return NULL;
}

struct node *fs_resolve(const char *path)
{
    if (path == NULL || root == NULL) return NULL;

    size_t len = kstrlen(path);
    if (len >= FS_PATH_MAX) return NULL;

    struct node *cur = (path[0] == '/') ? root : cwd;
    char name[FS_NAME_MAX + 1];
    size_t i = 0;

    while (i < len) {
        while (i < len && path[i] == '/') i++;    // skip slashes
        if (i >= len) break;

        size_t n = 0;
        while (i < len && path[i] != '/') {
            if (n >= FS_NAME_MAX) return NULL;    // component too long
            name[n++] = path[i++];
        }
        name[n] = '\0';

        cur = fs_lookup(cur, name);               // NULL if cur isn't a directory
        if (cur == NULL) return NULL;
    }
    return cur;
}

int fs_split_path(const char *path, struct node **dir_out, char *name_out)
{
    size_t len = kstrlen(path);
    if (len == 0 || len >= FS_PATH_MAX) return FS_ERR_NAME;

    int slash = -1;                               // index of the last '/'
    for (size_t i = 0; i < len; i++) {
        if (path[i] == '/') slash = (int)i;
    }

    const char *name = path;
    struct node *dir = cwd;

    if (slash >= 0) {
        name = path + slash + 1;

        if (slash == 0) {
            dir = root;
        } else {
            char dirpart[FS_PATH_MAX];
            for (int i = 0; i < slash; i++) dirpart[i] = path[i];
            dirpart[slash] = '\0';

            dir = fs_resolve(dirpart);
            if (dir == NULL) return FS_ERR_NOT_FOUND;
        }
    }

    if (!dir->is_dir) return FS_ERR_NOT_DIR;
    if (kstrlen(name) > FS_NAME_MAX) return FS_ERR_NAME;

    size_t i = 0;
    while (name[i]) {
        name_out[i] = name[i];
        i++;
    }
    name_out[i] = '\0';

    *dir_out = dir;
    return FS_OK;
}

int fs_create(struct node *dir, const char *name, bool is_dir, struct node **out)
{
    if (dir == NULL || !dir->is_dir) return FS_ERR_NOT_DIR;
    if (!valid_name(name)) return FS_ERR_NAME;
    if (fs_lookup(dir, name) != NULL) return FS_ERR_EXISTS;

    struct node *n = kzalloc(sizeof(struct node));
    if (n == NULL) return FS_ERR_NOMEM;

    size_t i = 0;
    while (name[i]) {
        n->name[i] = name[i];
        i++;
    }
    n->name[i] = '\0';
    n->is_dir = is_dir;
    n->parent = dir;

    // Append at the end so ls shows files in creation order.
    if (dir->children == NULL) {
        dir->children = n;
    } else {
        struct node *c = dir->children;
        while (c->next != NULL) c = c->next;
        c->next = n;
    }

    if (out != NULL) *out = n;
    return FS_OK;
}

int fs_remove(struct node *n)
{
    if (n == NULL) return FS_ERR_NOT_FOUND;
    if (n == root || n == cwd) return FS_ERR_BUSY;
    if (n->is_dir && n->children != NULL) return FS_ERR_NOT_EMPTY;

    // Unlink from the parent's child list.
    struct node *p = n->parent;
    if (p->children == n) {
        p->children = n->next;
    } else {
        struct node *c = p->children;
        while (c != NULL && c->next != n) c = c->next;
        if (c != NULL) c->next = n->next;
    }

    kfree(n->data);          // kfree(NULL) is fine
    kfree(n);
    return FS_OK;
}

int fs_write(struct node *file, const char *buf, size_t len)
{
    if (file == NULL) return FS_ERR_NOT_FOUND;
    if (file->is_dir) return FS_ERR_IS_DIR;

    char *fresh = NULL;
    if (len > 0) {
        fresh = kmalloc(len + 1);
        if (fresh == NULL) return FS_ERR_NOMEM;

        for (size_t i = 0; i < len; i++) fresh[i] = buf[i];
        fresh[len] = '\0';
    }

    kfree(file->data);       // only after the new buffer exists
    file->data = fresh;
    file->size = len;
    return FS_OK;
}

void fs_path(struct node *n, char *buf, size_t max)
{
    if (max == 0) return;

    char tmp[FS_PATH_MAX];
    size_t pos = sizeof tmp - 1;
    tmp[pos] = '\0';

    while (n != NULL && n != root) {
        size_t len = kstrlen(n->name);
        if (pos < len + 1) break;                 // too deep to fit, cut it off

        pos -= len;
        for (size_t i = 0; i < len; i++) tmp[pos + i] = n->name[i];
        tmp[--pos] = '/';

        n = n->parent;
    }

    if (pos == sizeof tmp - 1) tmp[--pos] = '/';  // the root itself

    size_t outlen = kstrlen(&tmp[pos]);
    if (outlen >= max) outlen = max - 1;

    for (size_t i = 0; i < outlen; i++) buf[i] = tmp[pos + i];
    buf[outlen] = '\0';
}

const char *fs_strerror(int err)
{
    switch (err) {
    case FS_OK:            return "ok";
    case FS_ERR_EXISTS:    return "already exists";
    case FS_ERR_NOT_FOUND: return "no such file or directory";
    case FS_ERR_NOT_DIR:   return "not a directory";
    case FS_ERR_IS_DIR:    return "is a directory";
    case FS_ERR_NOT_EMPTY: return "directory not empty";
    case FS_ERR_NAME:      return "invalid name (empty, too long, or contains '/')";
    case FS_ERR_NOMEM:     return "out of memory";
    case FS_ERR_BUSY:      return "in use (root or current directory)";
    default:               return "unknown error";
    }
}