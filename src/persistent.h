#ifndef PERSISTENT_H
#define PERSISTENT_H

#include "common.h"

/* Writes the document list and the inverted index to a text file.
   Returns 1 on success, 0 on failure. */
int save_index(const char *filename,
               const Document *docs, int doc_count, long total_terms,
               const VocabEntry *vocab, int vocab_count);

/* Reads a file written by save_index and rebuilds the documents and the index.
   The caller must free any index it already has before calling this.
   Returns 1 on success, 0 on failure. On failure nothing is changed. */
int load_index(const char *filename,
               Document *docs, int *doc_count, long *total_terms,
               VocabEntry **vocab_ptr, int *vocab_count, int *vocab_capacity,
               long *total_postings);

#endif
