#ifndef INDEX_H
#define INDEX_H

#include "common.h"

/* Searches the vocabulary array for a term.
   Returns the term's position, or -1 when it is missing. */
int find_term_index(VocabEntry *vocab, int vocab_count, const char *term);

/* Adds one occurrence of term in document doc_id to the inverted index.
   Grows the vocabulary array when needed. Sets *is_new_in_doc to 1 when this
   is the first time the term appears in that document, otherwise 0. */
void add_to_index(VocabEntry **vocab_ptr, int *vocab_count, int *vocab_capacity,
                  const char *term, int doc_id, int *is_new_in_doc);

/* Frees every posting node and then the vocabulary array. */
void free_index(VocabEntry *vocab, int vocab_count);

#endif
