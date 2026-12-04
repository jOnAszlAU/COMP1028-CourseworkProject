#ifndef COMMON_H
#define COMMON_H

// limits for the data structures used by the search system
// this is the biggest size allowed for one word buffer
// only 49 letters can be stored in practice, because the 50th slot holds '\0'
// that '\0' is the c-language end marker, so c knows where the word string stops
#define MAX_WORD_LEN 50
#define MAX_PATH_LEN 256
#define MAX_DOCS 20000
#define MAX_QUERY_LEN 256
#define MAX_QUERY_WORDS 20

// basic information about one text document
typedef struct Document{
    int doc_id; // unique number assigned when the document is loaded
    char filepath[MAX_PATH_LEN]; // location of the document on disk
    int total_terms; // number of searchable words in the document
    int unique_terms; // number of different searchable words in the document
    int is_valid; // 1 means this document can be used, 0 means it cannot
} Document;

// one entry in a term's posting list
// a posting list is basically a small record of every document that contains a word
// for example, "cat" can have one posting for document 1 and another for document 7
// the postings explain: this document has the word, and this is how many times
typedef struct PostingNode {
    int doc_id; // document that contains this term
    int term_freq; // number of times the term appears in that document
    struct PostingNode *next; // pointer to the next posting, like a chain link
} PostingNode;

// one searchable term in the inverted index
typedef struct VocabEntry {
    char term[MAX_WORD_LEN]; // normalized lowercase word
    int doc_freq; // number of documents containing this term
    // postings is the linked posting list for this term
    // it says which documents contain the term and how often it appears in each
    PostingNode *postings;
} VocabEntry;

// all ranking information collected for one search match
typedef struct SearchResult {
    int doc_id; // document number for this match
    double score; // tf-idf score used to rank the match
    int matched_count; // number of unique query terms found here
    char matched_list[256]; // readable list of matching query terms
} SearchResult;

#endif
