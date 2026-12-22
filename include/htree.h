/* ------------------- htree.h -------------------- */

#ifndef HTREE_H
#define HTREE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* ---- Huffman tree structure for building ---- */
struct htree {
    uint32_t cnt; /* character frequency         */
    int parent;   /* offset to parent node       */
    int right;    /* offset to right child node  */
    int left;     /* offset to left child node   */
};

/* ---- Huffman tree structure in compressed file ---- */
struct htr {
    int right; /* offset to right child node  */
    int left;  /* offset to left child node   */
};

struct htr *df_help_tree(void);
void df_set_help_tree(struct htr *t);

void df_htree_build(void);
struct htree *df_huff_nodes(void);
void df_huff_set_nodes(struct htree *p);
int df_huff_root(void);
int df_huff_treect(void);


#ifdef __cplusplus
}
#endif

#endif
