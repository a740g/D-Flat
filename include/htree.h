/* ------------------- htree.h -------------------- */

#ifndef HTREE_H
#define HTREE_H

#include <stdint.h>

/* ---- Huffman tree structure for building ---- */
struct htree    {
    uint32_t cnt;        /* character frequency         */
    int parent;             /* offset to parent node       */
    int right;              /* offset to right child node  */
    int left;               /* offset to left child node   */
};

/* ---- Huffman tree structure in compressed file ---- */
struct htr    {
    int right;              /* offset to right child node  */
    int left;               /* offset to left child node   */
};

extern struct htr *HelpTree;

void buildtree(void);
FILE *OpenHelpFile(const char *fn, const char *md);
void HelpFilePosition(long *, int *);
char *GetHelpLine(void);
void SeekHelpLine(long, int);

#endif
