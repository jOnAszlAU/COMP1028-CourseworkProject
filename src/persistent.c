#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "persistent.h"
#include "index.h"

// first line of every index file, so we can reject files that are not ours
#define INDEX_HEADER "SEARCHINDEX v1"

/*
 * File format (plain text, so it can be opened and checked by eye):
 *
 *   SEARCHINDEX v1
 *   DOCS <doc_count> TOTAL_TERMS <total_terms>
 *   <doc_id> <total_terms> <unique_terms> <is_valid> <filepath>   (one line per document)
 *   VOCAB <vocab_count>
 *   <term> <doc_freq>                                              (one line per term)
 *   <doc_id> <term_freq>                                           (doc_freq lines, one per posting)
 *   END
 *
 * Pointers are never saved, because a memory address is meaningless the next
 * time the program runs. Only the data is saved, and load_index rebuilds the
 * linked lists with malloc.
 */

int save_index(const char *filename,
               const Document *docs, int doc_count, long total_terms,
               const VocabEntry *vocab, int vocab_count) {
    FILE *fp = fopen(filename, "w");
    if (fp == NULL) {
        printf("Error: could not open '%s' for writing.\n", filename);
        return 0;
    }

    fprintf(fp, "%s\n", INDEX_HEADER);

    // document section
    // the filepath goes last on the line because it may contain spaces
    fprintf(fp, "DOCS %d TOTAL_TERMS %ld\n", doc_count, total_terms);
    for (int i = 0; i < doc_count; i++) {
        fprintf(fp, "%d %d %d %d %s\n",
                docs[i].doc_id, docs[i].total_terms, docs[i].unique_terms,
                docs[i].is_valid, docs[i].filepath);
    }

    // vocabulary section: each term followed by its postings
    fprintf(fp, "VOCAB %d\n", vocab_count);
    for (int i = 0; i < vocab_count; i++) {
        fprintf(fp, "%s %d\n", vocab[i].term, vocab[i].doc_freq);

        const PostingNode *p = vocab[i].postings;
        while (p != NULL) {
            fprintf(fp, "%d %d\n", p->doc_id, p->term_freq);
            p = p->next;
        }
    }

    // end marker lets load_index detect a file that was cut off
    fprintf(fp, "END\n");

    // fclose can fail too (e.g. disk full), so check it
    if (fclose(fp) != 0) {
        printf("Error: failed to finish writing '%s'.\n", filename);
        return 0;
    }
    return 1;
}

int load_index(const char *filename,
               Document *docs, int *doc_count, long *total_terms,
               VocabEntry **vocab_ptr, int *vocab_count, int *vocab_capacity,
               long *total_postings) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("Error: could not open '%s' for reading.\n", filename);
        return 0;
    }

    // everything is read into these local variables first
    // the caller's variables are only changed at the end, once loading succeeded
    Document *new_docs = NULL;
    VocabEntry *new_vocab = NULL;
    int new_doc_count = 0;
    long new_total_terms = 0;
    int new_vocab_count = 0;
    int terms_filled = 0; // how many vocab entries are ready, so cleanup frees only those
    long new_postings = 0;
    char line[MAX_PATH_LEN + 64];

    // 1. check the header line
    if (fgets(line, sizeof(line), fp) == NULL) {
        goto fail;
    }
    line[strcspn(line, "\r\n")] = '\0'; // remove the newline at the end
    if (strcmp(line, INDEX_HEADER) != 0) {
        printf("Error: '%s' is not a saved index file.\n", filename);
        goto fail;
    }

    // 2. read the DOCS line
    if (fgets(line, sizeof(line), fp) == NULL ||
        sscanf(line, "DOCS %d TOTAL_TERMS %ld", &new_doc_count, &new_total_terms) != 2 ||
        new_doc_count < 0 || new_doc_count > MAX_DOCS || new_total_terms < 0) {
        goto fail;
    }

    // 3. read each document line
    // malloc instead of a local array: MAX_DOCS documents are too big for the stack
    new_docs = malloc((new_doc_count > 0 ? new_doc_count : 1) * sizeof(Document));
    if (new_docs == NULL) {
        goto fail;
    }
    for (int i = 0; i < new_doc_count; i++) {
        Document *d = &new_docs[i];
        if (fgets(line, sizeof(line), fp) == NULL) {
            goto fail;
        }
        line[strcspn(line, "\r\n")] = '\0';
        // %255[^\n] reads the rest of the line, spaces included, up to 255 chars
        if (sscanf(line, "%d %d %d %d %255[^\n]",
                   &d->doc_id, &d->total_terms, &d->unique_terms,
                   &d->is_valid, d->filepath) != 5) {
            goto fail;
        }
    }

    // 4. read the VOCAB line and allocate the vocabulary array
    if (fgets(line, sizeof(line), fp) == NULL ||
        sscanf(line, "VOCAB %d", &new_vocab_count) != 1 ||
        new_vocab_count < 0) {
        goto fail;
    }
    new_vocab = malloc((new_vocab_count > 0 ? new_vocab_count : 1) * sizeof(VocabEntry));
    if (new_vocab == NULL) {
        goto fail;
    }

    // 5. read each term and rebuild its posting list
    for (int i = 0; i < new_vocab_count; i++) {
        VocabEntry *v = &new_vocab[i];
        int df;

        // %49s: at most 49 letters, leaving room for '\0' in the 50-char buffer
        if (fgets(line, sizeof(line), fp) == NULL ||
            sscanf(line, "%49s %d", v->term, &df) != 2 ||
            df <= 0 || df > new_doc_count) {
            goto fail;
        }
        v->doc_freq = df;
        v->postings = NULL;
        terms_filled++; // from now on this entry can be freed safely

        PostingNode *tail = NULL; // last node, so new nodes go on the end and keep the saved order
        for (int j = 0; j < df; j++) {
            int doc_id, freq;
            if (fgets(line, sizeof(line), fp) == NULL ||
                sscanf(line, "%d %d", &doc_id, &freq) != 2 ||
                freq <= 0) {
                goto fail;
            }

            PostingNode *node = malloc(sizeof(PostingNode));
            if (node == NULL) {
                goto fail;
            }
            node->doc_id = doc_id;
            node->term_freq = freq;
            node->next = NULL;

            if (tail == NULL) {
                v->postings = node; // first posting becomes the head of the list
            } else {
                tail->next = node;
            }
            tail = node;
            new_postings++;
        }
    }

    // 6. the file must finish with END
    if (fgets(line, sizeof(line), fp) == NULL) {
        goto fail;
    }
    line[strcspn(line, "\r\n")] = '\0';
    if (strcmp(line, "END") != 0) {
        goto fail;
    }

    fclose(fp);

    // 7. success: hand everything over to the caller
    memcpy(docs, new_docs, new_doc_count * sizeof(Document));
    free(new_docs);
    *doc_count = new_doc_count;
    *total_terms = new_total_terms;
    *vocab_ptr = new_vocab;
    *vocab_count = new_vocab_count;
    *vocab_capacity = (new_vocab_count > 0 ? new_vocab_count : 1);
    *total_postings = new_postings;
    return 1;

fail:
    // one shared cleanup path, so every error frees memory and closes the file
    printf("Error: could not load index from '%s' (file missing data or corrupted).\n", filename);
    fclose(fp);
    free(new_docs);
    if (new_vocab != NULL) {
        free_index(new_vocab, terms_filled); // frees the filled entries' postings, then the array
    }
    return 0;
}
