#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <climits>
#include <vector>

using namespace std;

// ===================== Constants =====================
static const int KEY_SIZE = 64;
static const int ORDER = 56;
static const int MIN_KEYS = ORDER / 2; // 28

// ===================== Node Struct =====================
struct Node {
    int32_t is_leaf;
    int32_t n;
    int32_t parent;
    int32_t next;       // leaf chain sibling
    char keys[ORDER + 1][KEY_SIZE];
    int32_t values[ORDER + 1];
    int32_t children[ORDER + 2];
};

// ===================== Fast I/O (refillable buffer) =====================
static char ibuf[1 << 20];  // 1 MB
static int ipos = 0, ilen = 0;

static inline int read_char() {
    if (ipos >= ilen) {
        ilen = (int)fread(ibuf, 1, sizeof(ibuf), stdin);
        ipos = 0;
        if (ilen == 0) return -1;
    }
    return (unsigned char)ibuf[ipos++];
}

static int read_int() {
    int c = read_char();
    while (c == ' ' || c == '\n' || c == '\r' || c == '\t') c = read_char();
    int neg = 0;
    if (c == '-') { neg = 1; c = read_char(); }
    int v = 0;
    while (c >= '0' && c <= '9') { v = v * 10 + c - '0'; c = read_char(); }
    return neg ? -v : v;
}

static void read_str(char *buf) {
    int c = read_char();
    while (c == ' ' || c == '\n' || c == '\r' || c == '\t') c = read_char();
    int len = 0;
    while (c != -1 && c != ' ' && c != '\n' && c != '\r' && c != '\t') {
        if (len < 127) buf[len++] = (char)c;
        c = read_char();
    }
    buf[len] = '\0';
}

static char obuf[1 << 20];  // 1 MB
static int opos = 0;

static void flush_out() {
    fwrite(obuf, 1, opos, stdout);
    opos = 0;
}

static inline void write_char(char c) {
    if (opos >= (int)sizeof(obuf)) flush_out();
    obuf[opos++] = c;
}

static void write_str(const char *s) {
    int len = 0;
    while (s[len]) len++;
    if (opos + len > (int)sizeof(obuf)) flush_out();
    memcpy(obuf + opos, s, len);
    opos += len;
}

static void write_int(int v) {
    if (opos + 12 > (int)sizeof(obuf)) flush_out();
    if (v == 0) { obuf[opos++] = '0'; return; }
    unsigned int u;
    if (v < 0) { obuf[opos++] = '-'; u = (unsigned int)(-(long long)v); }
    else u = (unsigned int)v;
    char tmp[12];
    int len = 0;
    while (u > 0) { tmp[len++] = '0' + u % 10; u /= 10; }
    while (len > 0) obuf[opos++] = tmp[--len];
}

// ===================== B+ Tree =====================
class BPT {
public:
    vector<Node> nodes;
    int root;
    const char *filename;

    BPT(const char *fname) : filename(fname), root(-1) {
        nodes.reserve(8192);
        load();
    }

    ~BPT() { save(); }

    int alloc_node(bool leaf) {
        Node node;
        memset(&node, 0, sizeof(Node));
        node.is_leaf = leaf ? 1 : 0;
        node.n = 0;
        node.parent = -1;
        node.next = -1;
        nodes.push_back(node);
        return (int)nodes.size() - 1;
    }

    void load() {
        FILE *f = fopen(filename, "rb");
        if (!f) {
            root = alloc_node(true);
            return;
        }
        int32_t r, cnt;
        if (fread(&r, sizeof(int32_t), 1, f) != 1 ||
            fread(&cnt, sizeof(int32_t), 1, f) != 1) {
            fclose(f);
            root = alloc_node(true);
            return;
        }
        root = r;
        nodes.resize(cnt);
        size_t got = fread(nodes.data(), sizeof(Node), cnt, f);
        (void)got;
        fclose(f);
    }

    void save() {
        FILE *f = fopen(filename, "wb");
        if (!f) return;
        int32_t r = root, cnt = (int32_t)nodes.size();
        fwrite(&r, sizeof(int32_t), 1, f);
        fwrite(&cnt, sizeof(int32_t), 1, f);
        fwrite(nodes.data(), sizeof(Node), cnt, f);
        fclose(f);
    }

    // Compare composite keys: (idxA, valA) vs (idxB, valB)
    static inline int cmp(const char *idxA, int valA, const char *idxB, int valB) {
        int c = memcmp(idxA, idxB, KEY_SIZE);
        if (c != 0) return c;
        if (valA < valB) return -1;
        if (valA > valB) return 1;
        return 0;
    }

    static inline void copy_key(char *dst, const char *src) {
        memcpy(dst, src, KEY_SIZE);
    }

    // Find leaf node for composite key (index, value)
    int find_leaf(const char *index, int value) {
        int cur = root;
        while (!nodes[cur].is_leaf) {
            int lo = 0, hi = nodes[cur].n;
            while (lo < hi) {
                int mid = (lo + hi) >> 1;
                if (cmp(index, value, nodes[cur].keys[mid], nodes[cur].values[mid]) < 0)
                    hi = mid;
                else
                    lo = mid + 1;
            }
            cur = nodes[cur].children[lo];
        }
        return cur;
    }

    // ============ Insert ============
    void insert(const char *index, int value) {
        char key[KEY_SIZE];
        memset(key, 0, KEY_SIZE);
        int len = (int)strlen(index);
        if (len > KEY_SIZE) len = KEY_SIZE;
        memcpy(key, index, len);

        int leaf = find_leaf(key, value);

        // Binary search for insert position
        int lo = 0, hi = nodes[leaf].n;
        while (lo < hi) {
            int mid = (lo + hi) >> 1;
            if (cmp(nodes[leaf].keys[mid], nodes[leaf].values[mid], key, value) < 0)
                lo = mid + 1;
            else
                hi = mid;
        }
        int pos = lo;

        // Check duplicate
        if (pos < nodes[leaf].n &&
            cmp(nodes[leaf].keys[pos], nodes[leaf].values[pos], key, value) == 0)
            return;

        // Shift and insert
        for (int i = nodes[leaf].n; i > pos; i--) {
            copy_key(nodes[leaf].keys[i], nodes[leaf].keys[i - 1]);
            nodes[leaf].values[i] = nodes[leaf].values[i - 1];
        }
        copy_key(nodes[leaf].keys[pos], key);
        nodes[leaf].values[pos] = value;
        nodes[leaf].n++;

        if (nodes[leaf].n > ORDER) {
            split_leaf(leaf);
        }
    }

    void split_leaf(int leaf) {
        int total = nodes[leaf].n;
        int mid = (total + 1) / 2; // first entry of right leaf
        int right = alloc_node(true);

        int rightCount = total - mid;
        for (int i = 0; i < rightCount; i++) {
            copy_key(nodes[right].keys[i], nodes[leaf].keys[mid + i]);
            nodes[right].values[i] = nodes[leaf].values[mid + i];
        }
        nodes[right].n = rightCount;
        nodes[leaf].n = mid;

        nodes[right].next = nodes[leaf].next;
        nodes[leaf].next = right;

        // Separator = first key of right leaf
        char sepKey[KEY_SIZE];
        copy_key(sepKey, nodes[right].keys[0]);
        int sepVal = nodes[right].values[0];

        insert_into_parent(leaf, right, sepKey, sepVal);
    }

    void insert_into_parent(int left, int right, const char *sepKey, int sepVal) {
        if (left == root) {
            int newRoot = alloc_node(false);
            nodes[newRoot].n = 1;
            copy_key(nodes[newRoot].keys[0], sepKey);
            nodes[newRoot].values[0] = sepVal;
            nodes[newRoot].children[0] = left;
            nodes[newRoot].children[1] = right;
            nodes[left].parent = newRoot;
            nodes[right].parent = newRoot;
            root = newRoot;
            return;
        }

        int parent = nodes[left].parent;

        // Find position of left child in parent
        int pos = 0;
        while (pos <= nodes[parent].n && nodes[parent].children[pos] != left)
            pos++;

        // Insert separator key and right child at pos
        for (int i = nodes[parent].n; i > pos; i--) {
            copy_key(nodes[parent].keys[i], nodes[parent].keys[i - 1]);
            nodes[parent].values[i] = nodes[parent].values[i - 1];
            nodes[parent].children[i + 1] = nodes[parent].children[i];
        }
        copy_key(nodes[parent].keys[pos], sepKey);
        nodes[parent].values[pos] = sepVal;
        nodes[parent].children[pos + 1] = right;
        nodes[right].parent = parent;
        nodes[parent].n++;

        if (nodes[parent].n > ORDER) {
            split_internal(parent);
        }
    }

    void split_internal(int nodeId) {
        int total = nodes[nodeId].n; // ORDER + 1
        int mid = total / 2;
        int right = alloc_node(false);

        int rightKeyCount = total - mid - 1;
        for (int i = 0; i < rightKeyCount; i++) {
            copy_key(nodes[right].keys[i], nodes[nodeId].keys[mid + 1 + i]);
            nodes[right].values[i] = nodes[nodeId].values[mid + 1 + i];
        }
        for (int i = 0; i <= rightKeyCount; i++) {
            nodes[right].children[i] = nodes[nodeId].children[mid + 1 + i];
            nodes[nodes[right].children[i]].parent = right;
        }
        nodes[right].n = rightKeyCount;

        char sepKey[KEY_SIZE];
        copy_key(sepKey, nodes[nodeId].keys[mid]);
        int sepVal = nodes[nodeId].values[mid];

        nodes[nodeId].n = mid;

        insert_into_parent(nodeId, right, sepKey, sepVal);
    }

    // ============ Find ============
    void find(const char *index) {
        char key[KEY_SIZE];
        memset(key, 0, KEY_SIZE);
        int len = (int)strlen(index);
        if (len > KEY_SIZE) len = KEY_SIZE;
        memcpy(key, index, len);

        int leaf = find_leaf(key, INT_MIN);

        // Find first entry with matching index in this leaf
        int lo = 0, hi = nodes[leaf].n;
        while (lo < hi) {
            int mid = (lo + hi) >> 1;
            if (memcmp(nodes[leaf].keys[mid], key, KEY_SIZE) < 0)
                lo = mid + 1;
            else
                hi = mid;
        }
        int pos = lo;

        bool first = true;
        while (leaf != -1) {
            while (pos < nodes[leaf].n) {
                if (memcmp(nodes[leaf].keys[pos], key, KEY_SIZE) != 0) {
                    if (first) write_str("null");
                    write_char('\n');
                    return;
                }
                if (!first) write_char(' ');
                write_int(nodes[leaf].values[pos]);
                first = false;
                pos++;
            }
            leaf = nodes[leaf].next;
            pos = 0;
        }

        if (first) write_str("null");
        write_char('\n');
    }

    // ============ Remove ============
    void remove(const char *index, int value) {
        char key[KEY_SIZE];
        memset(key, 0, KEY_SIZE);
        int len = (int)strlen(index);
        if (len > KEY_SIZE) len = KEY_SIZE;
        memcpy(key, index, len);

        int leaf = find_leaf(key, value);

        // Binary search
        int lo = 0, hi = nodes[leaf].n;
        while (lo < hi) {
            int mid = (lo + hi) >> 1;
            if (cmp(nodes[leaf].keys[mid], nodes[leaf].values[mid], key, value) < 0)
                lo = mid + 1;
            else
                hi = mid;
        }
        int pos = lo;

        if (pos >= nodes[leaf].n ||
            cmp(nodes[leaf].keys[pos], nodes[leaf].values[pos], key, value) != 0)
            return; // not found

        // Remove entry
        for (int i = pos; i < nodes[leaf].n - 1; i++) {
            copy_key(nodes[leaf].keys[i], nodes[leaf].keys[i + 1]);
            nodes[leaf].values[i] = nodes[leaf].values[i + 1];
        }
        nodes[leaf].n--;

        if (leaf == root) return;
        if (nodes[leaf].n < MIN_KEYS) {
            handle_underflow(leaf);
        }
    }

    // ============ Underflow Handling ============
    void handle_underflow(int nodeId) {
        if (nodeId == root) {
            if (!nodes[nodeId].is_leaf && nodes[nodeId].n == 0) {
                root = nodes[nodeId].children[0];
                nodes[root].parent = -1;
            }
            return;
        }

        int parent = nodes[nodeId].parent;
        int pos = 0;
        while (pos <= nodes[parent].n && nodes[parent].children[pos] != nodeId)
            pos++;

        int leftSib = (pos > 0) ? nodes[parent].children[pos - 1] : -1;
        int rightSib = (pos < nodes[parent].n) ? nodes[parent].children[pos + 1] : -1;

        if (nodes[nodeId].is_leaf) {
            if (leftSib != -1 && nodes[leftSib].n > MIN_KEYS) {
                borrow_leaf_left(nodeId, leftSib, parent, pos);
            } else if (rightSib != -1 && nodes[rightSib].n > MIN_KEYS) {
                borrow_leaf_right(nodeId, rightSib, parent, pos);
            } else if (leftSib != -1) {
                merge_leaf(leftSib, nodeId, parent, pos - 1);
                fix_parent(parent);
            } else if (rightSib != -1) {
                merge_leaf(nodeId, rightSib, parent, pos);
                fix_parent(parent);
            }
        } else {
            if (leftSib != -1 && nodes[leftSib].n > MIN_KEYS) {
                borrow_internal_left(nodeId, leftSib, parent, pos);
            } else if (rightSib != -1 && nodes[rightSib].n > MIN_KEYS) {
                borrow_internal_right(nodeId, rightSib, parent, pos);
            } else if (leftSib != -1) {
                merge_internal(leftSib, nodeId, parent, pos - 1);
                fix_parent(parent);
            } else if (rightSib != -1) {
                merge_internal(nodeId, rightSib, parent, pos);
                fix_parent(parent);
            }
        }
    }

    void fix_parent(int parent) {
        if (parent == root) {
            if (nodes[parent].n == 0 && !nodes[parent].is_leaf) {
                root = nodes[parent].children[0];
                nodes[root].parent = -1;
            }
        } else if (nodes[parent].n < MIN_KEYS) {
            handle_underflow(parent);
        }
    }

    void borrow_leaf_left(int nodeId, int leftSib, int parent, int pos) {
        for (int i = nodes[nodeId].n; i > 0; i--) {
            copy_key(nodes[nodeId].keys[i], nodes[nodeId].keys[i - 1]);
            nodes[nodeId].values[i] = nodes[nodeId].values[i - 1];
        }
        int leftLast = nodes[leftSib].n - 1;
        copy_key(nodes[nodeId].keys[0], nodes[leftSib].keys[leftLast]);
        nodes[nodeId].values[0] = nodes[leftSib].values[leftLast];
        nodes[leftSib].n--;
        nodes[nodeId].n++;

        copy_key(nodes[parent].keys[pos - 1], nodes[nodeId].keys[0]);
        nodes[parent].values[pos - 1] = nodes[nodeId].values[0];
    }

    void borrow_leaf_right(int nodeId, int rightSib, int parent, int pos) {
        int nodeLast = nodes[nodeId].n;
        copy_key(nodes[nodeId].keys[nodeLast], nodes[rightSib].keys[0]);
        nodes[nodeId].values[nodeLast] = nodes[rightSib].values[0];
        nodes[nodeId].n++;

        for (int i = 0; i < nodes[rightSib].n - 1; i++) {
            copy_key(nodes[rightSib].keys[i], nodes[rightSib].keys[i + 1]);
            nodes[rightSib].values[i] = nodes[rightSib].values[i + 1];
        }
        nodes[rightSib].n--;

        copy_key(nodes[parent].keys[pos], nodes[rightSib].keys[0]);
        nodes[parent].values[pos] = nodes[rightSib].values[0];
    }

    void merge_leaf(int left, int right, int parent, int keyPos) {
        int leftN = nodes[left].n;
        int rightN = nodes[right].n;
        for (int i = 0; i < rightN; i++) {
            copy_key(nodes[left].keys[leftN + i], nodes[right].keys[i]);
            nodes[left].values[leftN + i] = nodes[right].values[i];
        }
        nodes[left].n = leftN + rightN;
        nodes[left].next = nodes[right].next;

        for (int i = keyPos; i < nodes[parent].n - 1; i++) {
            copy_key(nodes[parent].keys[i], nodes[parent].keys[i + 1]);
            nodes[parent].values[i] = nodes[parent].values[i + 1];
            nodes[parent].children[i + 1] = nodes[parent].children[i + 2];
        }
        nodes[parent].n--;
    }

    void borrow_internal_left(int nodeId, int leftSib, int parent, int pos) {
        for (int i = nodes[nodeId].n; i > 0; i--) {
            copy_key(nodes[nodeId].keys[i], nodes[nodeId].keys[i - 1]);
            nodes[nodeId].values[i] = nodes[nodeId].values[i - 1];
        }
        for (int i = nodes[nodeId].n + 1; i > 0; i--) {
            nodes[nodeId].children[i] = nodes[nodeId].children[i - 1];
        }

        copy_key(nodes[nodeId].keys[0], nodes[parent].keys[pos - 1]);
        nodes[nodeId].values[0] = nodes[parent].values[pos - 1];

        int leftLastChild = nodes[leftSib].n;
        nodes[nodeId].children[0] = nodes[leftSib].children[leftLastChild];
        nodes[nodes[nodeId].children[0]].parent = nodeId;

        int leftLastKey = nodes[leftSib].n - 1;
        copy_key(nodes[parent].keys[pos - 1], nodes[leftSib].keys[leftLastKey]);
        nodes[parent].values[pos - 1] = nodes[leftSib].values[leftLastKey];

        nodes[leftSib].n--;
        nodes[nodeId].n++;
    }

    void borrow_internal_right(int nodeId, int rightSib, int parent, int pos) {
        int nodeLast = nodes[nodeId].n;
        copy_key(nodes[nodeId].keys[nodeLast], nodes[parent].keys[pos]);
        nodes[nodeId].values[nodeLast] = nodes[parent].values[pos];

        nodes[nodeId].children[nodeLast + 1] = nodes[rightSib].children[0];
        nodes[nodes[nodeId].children[nodeLast + 1]].parent = nodeId;
        nodes[nodeId].n++;

        copy_key(nodes[parent].keys[pos], nodes[rightSib].keys[0]);
        nodes[parent].values[pos] = nodes[rightSib].values[0];

        for (int i = 0; i < nodes[rightSib].n - 1; i++) {
            copy_key(nodes[rightSib].keys[i], nodes[rightSib].keys[i + 1]);
            nodes[rightSib].values[i] = nodes[rightSib].values[i + 1];
        }
        for (int i = 0; i < nodes[rightSib].n; i++) {
            nodes[rightSib].children[i] = nodes[rightSib].children[i + 1];
        }
        nodes[rightSib].n--;
    }

    void merge_internal(int left, int right, int parent, int keyPos) {
        int leftN = nodes[left].n;
        int rightN = nodes[right].n;

        copy_key(nodes[left].keys[leftN], nodes[parent].keys[keyPos]);
        nodes[left].values[leftN] = nodes[parent].values[keyPos];
        leftN++;

        for (int i = 0; i < rightN; i++) {
            copy_key(nodes[left].keys[leftN + i], nodes[right].keys[i]);
            nodes[left].values[leftN + i] = nodes[right].values[i];
        }
        for (int i = 0; i <= rightN; i++) {
            nodes[left].children[leftN + i] = nodes[right].children[i];
            nodes[nodes[left].children[leftN + i]].parent = left;
        }
        nodes[left].n = leftN + rightN;

        for (int i = keyPos; i < nodes[parent].n - 1; i++) {
            copy_key(nodes[parent].keys[i], nodes[parent].keys[i + 1]);
            nodes[parent].values[i] = nodes[parent].values[i + 1];
            nodes[parent].children[i + 1] = nodes[parent].children[i + 2];
        }
        nodes[parent].n--;
    }
};

// ===================== Main =====================
int main() {
    BPT tree("bpt_data");

    int n;
    if (scanf("%d", &n) != 1) { return 0; }

    char cmd[16], index[128];
    int value;

    for (int i = 0; i < n; i++) {
        if (scanf("%15s", cmd) != 1) break;
        if (cmd[0] == 'i') {
            if (scanf("%127s %d", index, &value) != 2) break;
            tree.insert(index, value);
        } else if (cmd[0] == 'd') {
            if (scanf("%127s %d", index, &value) != 2) break;
            tree.remove(index, value);
        } else {
            if (scanf("%127s", index) != 1) break;
            tree.find(index);
        }
    }

    flush_out();
    return 0;
}
