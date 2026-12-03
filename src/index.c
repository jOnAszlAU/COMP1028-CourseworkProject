#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "index.h"

// searches the vocabulary and returns a term's position, or -1 when missing
int find_term_index(VocabEntry *vocab, int vocab_count, const char *term) {
    for (int i = 0; i < vocab_count; i++) {
        // exact text match means this is the requested term
        if (strcmp(vocab[i].term, term) == 0) {
            return i;
        }
    }
    return -1;
}

void add_to_index(VocabEntry **vocab_ptr, int *vocab_count, int *vocab_capacity,
                  const char *term, int doc_id, int *is_new_in_doc) {
    // assume this is not the first time the term appears in this document
    *is_new_in_doc = 0;
    VocabEntry *vocab = *vocab_ptr;

    // find the term or add it below if this is the first time it was seen
    int idx = find_term_index(vocab, *vocab_count, term);

    if (idx == -1) {
        // grow the dynamic vocabulary array when it runs out of room
        if (*vocab_count >= *vocab_capacity) {
            int new_cap = (*vocab_capacity == 0) ? 1024 : (*vocab_capacity * 2);
            VocabEntry *temp = realloc(vocab, new_cap * sizeof(VocabEntry));
            if (temp == NULL) {
                printf("Error: Out of memory expanding vocabulary.\n");
                return;
            }
            vocab = temp;
            *vocab_ptr = vocab;
            *vocab_capacity = new_cap;
        }

        // create a new vocabulary entry with an empty posting list
        idx = *vocab_count;
        strcpy(vocab[idx].term, term);
        vocab[idx].doc_freq = 0;
        vocab[idx].postings = NULL;
        (*vocab_count)++;
    }

    // walk the term's posting list to find the current document
    // the first node might be document 1, then it points to document 7, and so on
    // prev remembers the last node in case a new node needs to be attached
    PostingNode *curr = vocab[idx].postings;
    PostingNode *prev = NULL;

    while (curr != NULL) {
        if ((*curr).doc_id == doc_id) {
            // this document already has the term, so just increase its frequency
            // for example, "cat" going from 1 to 2 means cat appeared twice here
            (*curr).term_freq++;
            return;
        }
        prev = curr;
        curr = (*curr).next;
    }

    // no posting exists for this document, so allocate and append a new node
    PostingNode *new_node = malloc(sizeof(PostingNode));
    if (new_node == NULL) {
        printf("Error: Out of memory allocating posting node.\n");
        return;
    }
    (*new_node).doc_id = doc_id;
    (*new_node).term_freq = 1;
    (*new_node).next = NULL;

    if (prev == NULL) {
        // this is the first posting for the term
        vocab[idx].postings = new_node;
    } else {
        // connect the new posting after the current final node
        (*prev).next = new_node;
    }

    // this term now appears in one more document
    vocab[idx].doc_freq++;
    *is_new_in_doc = 1;
}

// frees every posting node and then the vocabulary array
void free_index(VocabEntry *vocab, int vocab_count) {
    for (int i = 0; i < vocab_count; i++) {
        PostingNode *curr = vocab[i].postings;
        while (curr != NULL) {
            // save the next pointer before freeing the current node
            PostingNode *next_node = (*curr).next;
            free(curr);
            curr = next_node;
        }
    }
    free(vocab);
}
