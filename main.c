#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include "common.h"
#include "index.h"
#include "tokenizer.h"
#include "persistent.h"

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#else
#include <dirent.h>
#endif

// common words that are skipped because they usually do not help search ranking
const char *STOPWORDS[] = {
    "a", "about", "above", "after", "again", "against", "all", "am", "an", "and",
    "any", "are", "as", "at", "be", "because", "been", "before", "being", "below",
    "between", "both", "but", "by", "can", "could", "did", "do", "does", "doing",
    "down", "during", "each", "few", "for", "from", "further", "had", "has", "have",
    "having", "he", "her", "here", "hers", "herself", "him", "himself", "his", "how",
    "i", "if", "in", "into", "is", "it", "its", "itself", "just", "me",
    "more", "most", "my", "myself", "no", "nor", "not", "now", "of", "off",
    "on", "once", "only", "or", "other", "our", "ours", "ourselves", "out", "over",
    "own", "same", "she", "should", "so", "some", "such", "than", "that", "the",
    "their", "theirs", "them", "themselves", "then", "there", "these", "they", "this", "those",
    "through", "to", "too", "under", "until", "up", "very", "was", "we", "were",
    "what", "when", "where", "which", "while", "who", "whom", "why", "will", "with",
    "would", "you", "your", "yours", "yourself", "yourselves"
};

#define STOPWORD_COUNT (sizeof(STOPWORDS) / sizeof(STOPWORDS[0]))

// reads digits from a string and turns them into a non-negative integer
// leading spaces and tabs are ignored, and invalid input returns -1
int parse_non_negative_int(const char *str) {
    int i = 0; // start at the first character

    // skip any leading whitespace before the number
    while (str[i] == ' ' || str[i] == '\t') {
        i++;
    }

    // an empty or newline-only value is not a valid number
    if (str[i] == '\0' || str[i] == '\r' || str[i] == '\n') {
        return -1;
    }

    // build the integer one digit at a time
    int result = 0;
    while (str[i] != '\0' && str[i] != '\r' && str[i] != '\n') {
        // stop if a character is not between 0 and 9
        if (str[i] < '0' || str[i] > '9') {
            return -1;
        }
        // shift the previous digits and add the newest digit
        result = result * 10 + (str[i] - '0');
        i++;
    }

    return result;
}

// checks whether a word should be ignored during loading, indexing, or searching
int is_stopword(const char *word) {
    // one-letter words and empty words are never useful here
    if (word[0] == '\0' || word[1] == '\0') {
        return 1;
    }

    // compare the word against every item in the stopword list
    for (int i = 0; i < (int)STOPWORD_COUNT; i++) {
        if (strcmp(word, STOPWORDS[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

// checks if a file has no extension or ends with .txt
int is_valid_corpus_file(char filename[]) {
    // skip hidden files that start with a dot
    if (filename[0] == '.') {
        return 0;
    }

    // find the length of the filename and look for the last dot
    int len = 0;
    int last_dot = -1;
    while (filename[len] != '\0') {
        if (filename[len] == '.') {
            last_dot = len;
        }
        len++;
    }

    // if there is no dot, it is an extensionless file, so accept it
    if (last_dot == -1) {
        return 1;
    }

    // check if the characters after the dot are "txt" (in upper or lower case)
    if (len - last_dot == 4) {
        char c1 = tolower((unsigned char)filename[last_dot + 1]);
        char c2 = tolower((unsigned char)filename[last_dot + 2]);
        char c3 = tolower((unsigned char)filename[last_dot + 3]);

        if (c1 == 't' && c2 == 'x' && c3 == 't') {
            return 1;
        }
    }

    return 0;
}

// looks through a folder and writes all valid file paths into filelist.txt
void scan_folder(char folder_path[], FILE *out_file, int *file_count) {
#ifdef _WIN32
    char search_path[MAX_PATH_LEN];
    sprintf(search_path, "%s\\*", folder_path);

    WIN32_FIND_DATAA file_info;
    HANDLE hFind = FindFirstFileA(search_path, &file_info);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }

    do {
        if (strcmp(file_info.cFileName, ".") == 0 || strcmp(file_info.cFileName, "..") == 0) {
            continue;
        }

        char full_path[MAX_PATH_LEN];
        sprintf(full_path, "%s/%s", folder_path, file_info.cFileName);

        // if it is a subfolder, scan inside it too
        if (file_info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            scan_folder(full_path, out_file, file_count);
        } else {
            if (is_valid_corpus_file(file_info.cFileName) == 1) {
                fprintf(out_file, "%s\n", full_path);
                (*file_count)++;
            }
        }
    } while (FindNextFileA(hFind, &file_info) != 0);

    FindClose(hFind);
#else
    DIR *dir = opendir(folder_path);
    if (dir == NULL) {
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp((*entry).d_name, ".") == 0 || strcmp((*entry).d_name, "..") == 0) {
            continue;
        }

        char full_path[MAX_PATH_LEN];
        sprintf(full_path, "%s/%s", folder_path, (*entry).d_name);

        // try opening as a folder first to see if it is a subfolder
        DIR *sub_dir = opendir(full_path);
        if (sub_dir != NULL) {
            closedir(sub_dir);
            scan_folder(full_path, out_file, file_count);
        } else {
            if (is_valid_corpus_file((*entry).d_name) == 1) {
                fprintf(out_file, "%s\n", full_path);
                (*file_count)++;
            }
        }
    }

    closedir(dir);
#endif
}

// creates filelist.txt from the given corpus folder
int create_filelist(char folder_path[], char list_filename[]) {
    FILE *out_file = fopen(list_filename, "w");
    if (out_file == NULL) {
        printf("Error: Could not create '%s'.\n", list_filename);
        return 0;
    }

    int file_count = 0;
    scan_folder(folder_path, out_file, &file_count);
    fclose(out_file);

    printf("Created '%s' with %d files from '%s'.\n", list_filename, file_count, folder_path);
    return file_count;
}

// opens filelist.txt, checks each listed document, and records valid documents
int load_document_collection(const char *list_filename, Document *docs, long *total_terms_out) {
    FILE *list_file = fopen(list_filename, "r");
    if (list_file == NULL) {
        printf("Error: Could not open '%s'.\n", list_filename);
        return 0;
    }

    // counters and temporary storage used while scanning the collection
    int doc_count = 0;
    int next_doc_id = 1;
    long collection_total_terms = 0;
    char filepath[MAX_PATH_LEN];

    // process one filepath from the list on each pass
    while (fgets(filepath, sizeof(filepath), list_file) != NULL) {
        // enforce the maximum collection size
        if (doc_count >= MAX_DOCS) {
            break;
        }

        // remove newline and carriage-return characters from the filepath
        filepath[strcspn(filepath, "\r\n")] = '\0';
        if (filepath[0] == '\0') {
            continue;
        }

        // try to open this filepath just to validate and count its terms
        FILE *fp = fopen(filepath, "r");
        if (fp == NULL) {
            printf("Warning: Could not open '%s' (skipping)\n", filepath);
            continue;
        }

        // count searchable terms in this one document
        // word_buffer is a temporary character box used to build one word
        // if max_word_len is 50, the box holds 49 characters plus the final '\0'
        // buffer_index tracks how many letters have been put into the box
        int term_count = 0;
        char word_buffer[MAX_WORD_LEN];
        int buffer_index = 0;
        int ch;

        while ((ch = fgetc(fp)) != EOF) {
            // make matching case-insensitive
            ch = tolower((unsigned char)ch);
            if (isalpha((unsigned char)ch)) {
                // keep at most one less than the buffer limit for a null terminator
                if (buffer_index < MAX_WORD_LEN - 1) {
                    word_buffer[buffer_index++] = (char)ch;
                }
            } else {
                if (buffer_index > 0) {
                    // finish the current word and count it unless it is a stopword
                    word_buffer[buffer_index] = '\0';
                    if (!is_stopword(word_buffer)) {
                        term_count++;
                    }
                    buffer_index = 0;
                }
            }
        }

        // a word left at end-of-file may not end with punctuation
        if (buffer_index > 0) {
            word_buffer[buffer_index] = '\0';
            if (!is_stopword(word_buffer)) {
                term_count++;
            }
        }

        fclose(fp);

        // skip documents that have no usable searchable terms
        if (term_count == 0) {
            printf("Warning: '%s' is empty or has no searchable terms (skipping)\n", filepath);
            continue;
        }

        // store the validated document and reset the unique-term count for later indexing
        docs[doc_count].doc_id = next_doc_id;
        strncpy(docs[doc_count].filepath, filepath, MAX_PATH_LEN - 1);
        docs[doc_count].filepath[MAX_PATH_LEN - 1] = '\0';
        docs[doc_count].total_terms = term_count;
        docs[doc_count].unique_terms = 0;
        docs[doc_count].is_valid = 1;

        // include this document's terms in the collection-wide total
        collection_total_terms += term_count;
        doc_count++;
        next_doc_id++;
    }

    fclose(list_file);
    // report collection totals to the caller
    *total_terms_out = collection_total_terms;
    return doc_count;
}

// reads every loaded document and adds its terms to the inverted index
void build_inverted_index(Document *docs, int doc_count,
                          VocabEntry **vocab_ptr, int *vocab_count, int *vocab_capacity,
                          long *total_postings_out) {
    // count the number of document-to-term posting nodes created
    long total_postings = 0;

    for (int d = 0; d < doc_count; d++) {
        FILE *fp = fopen(docs[d].filepath, "r");
        if (fp == NULL) {
            // the file passed validation earlier, but skip it if it became unavailable
            continue;
        }

        // temporary buffer for constructing one word at a time
        // think of buffer_index as a cursor: index 0 is the first slot
        // each letter goes in the slot, buffer_index moves up, and '\0' ends the word
        // the extra '\0' slot is why this code checks MAX_WORD_LEN - 1
        char word_buffer[MAX_WORD_LEN];
        int buffer_index = 0;
        int ch;
        int is_new_in_doc = 0;
        docs[d].unique_terms = 0;

        while ((ch = fgetc(fp)) != EOF) {
            // normalize letters before comparison
            ch = tolower((unsigned char)ch);
            if (isalpha((unsigned char)ch)) {
                if (buffer_index < MAX_WORD_LEN - 1) {
                    word_buffer[buffer_index++] = (char)ch;
                }
            } else {
                if (buffer_index > 0) {
                    word_buffer[buffer_index] = '\0';
                    if (!is_stopword(word_buffer)) {
                        // add or update this term in the index
                        add_to_index(vocab_ptr, vocab_count, vocab_capacity,
                                     word_buffer, docs[d].doc_id, &is_new_in_doc);
                        if (is_new_in_doc) {
                            // count a posting only when this term is new to this document
                            docs[d].unique_terms++;
                            total_postings++;
                        }
                    }
                    buffer_index = 0;
                }
            }
        }

        // process a final word if punctuation was not present after it
        if (buffer_index > 0) {
            word_buffer[buffer_index] = '\0';
            if (!is_stopword(word_buffer)) {
                add_to_index(vocab_ptr, vocab_count, vocab_capacity,
                             word_buffer, docs[d].doc_id, &is_new_in_doc);
                if (is_new_in_doc) {
                    docs[d].unique_terms++;
                    total_postings++;
                }
            }
        }

        fclose(fp);
    }

    // send the posting count back to the menu for reporting
    *total_postings_out = total_postings;
}

// temporarily disabled menu feature: normalizes a term and prints its first postings
void inspect_term_postings(const char *raw_term, VocabEntry *vocab, int vocab_count) {
    char term[MAX_WORD_LEN];
    int idx = 0;

    // keep only alphabetic characters and convert everything to lowercase
    for (int i = 0; raw_term[i] != '\0' && idx < MAX_WORD_LEN - 1; i++) {
        if (isalpha((unsigned char)raw_term[i])) {
            term[idx++] = (char)tolower((unsigned char)raw_term[i]);
        }
    }
    term[idx] = '\0';

    // do not inspect empty or stopword terms
    if (term[0] == '\0' || is_stopword(term)) {
        printf("'%s' is a stopword or invalid term.\n", raw_term);
        return;
    }

    // stop with a clear message if the normalized term is absent
    int vocab_idx = find_term_index(vocab, vocab_count, term);
    if (vocab_idx == -1) {
        printf("Term '%s' is not in the inverted index.\n", term);
        return;
    }

    printf("\nTerm: %s\n", vocab[vocab_idx].term);
    PostingNode *p = vocab[vocab_idx].postings;
    int shown = 0;

    // show at most ten document postings for this term
    while (p != NULL && shown < 10) {
        printf(" -> Document %d (frequency %d)", (*p).doc_id, (*p).term_freq);
        p = (*p).next;
        shown++;
    }

    // indicate that additional documents exist when the list was truncated
    if (p != NULL) {
        printf(" -> ... (%d total documents)", vocab[vocab_idx].doc_freq);
    }
    printf("\n");
}

// sorts matches by matched-term count, score, and document id
void sort_results(SearchResult *results, int count) {
    // selection sort: place the best remaining result at each position
    for (int i = 0; i < count - 1; i++) {
        int best = i;
        for (int j = i + 1; j < count; j++) {
            // more matched query terms wins
            if (results[j].matched_count > results[best].matched_count) {
                best = j;
            } else if (results[j].matched_count == results[best].matched_count) {
                // for an equal match count, a larger score wins
                if (results[j].score > results[best].score) {
                    best = j;
                } else if (results[j].score == results[best].score &&
                           results[j].doc_id < results[best].doc_id) {
                    // use document id as the final stable tie-breaker
                    best = j;
                }
            }
        }

        if (best != i) {
            // swap the selected best result into the current rank
            SearchResult temp = results[i];
            results[i] = results[best];
            results[best] = temp;
        }
    }
}

// tokenizes a query, ranks matching documents with tf-idf, and prints the top results
void search_query(const char *raw_query, Document *docs, int doc_count,
                  VocabEntry *vocab, int vocab_count, int top_k) {
    // store unique normalized query terms, with a hard limit of 20
    char query_words[MAX_QUERY_WORDS][MAX_WORD_LEN];
    int is_wildcard_query[MAX_QUERY_WORDS] = {0}; //Track which words are wildcards
    int valid_query_terms = 0;

    // temporary word buffer shared across the tokenizer loop
    // it holds only the word currently being read, not the whole search query
    // buffer_index says how many letters are currently in the buffer
    // for a 50-character buffer size, the highest usable letter slot is 48
    // slot 49 is reserved for '\0', which is the c string end marker
    char word_buffer[MAX_WORD_LEN];
    int buffer_index = 0;

    // scan the raw query one character at a time
    for (int i = 0; ; i++) {
        unsigned char ch = (unsigned char)raw_query[i];

        if (ch != '\0' && (isalpha(ch) || ch == '*')) {
            if (buffer_index < MAX_WORD_LEN - 1) {
                word_buffer[buffer_index++] = (char)tolower(ch);
            }
        } else {
            if (buffer_index > 0) {
                // finish a word whenever punctuation or whitespace arrives
                word_buffer[buffer_index] = '\0';
                buffer_index = 0;

                if (!is_stopword(word_buffer) && valid_query_terms < MAX_QUERY_WORDS) {
                    
                    int len = strlen(word_buffer);
                  int has_wildcard = 0;
                  if (len > 0 && word_buffer[len - 1] == '*') {
                      has_wildcard = 1;
                      word_buffer[len - 1] = '\0'; // Strip the '*' to keep just the prefix string
                  }

                  // Prevent empty prefix (e.g. if user typed "*") from matching everything
                  if (word_buffer[0] == '\0') {
                      continue;
                  }

                  // check for repeated terms already accepted from this query

                    // check for repeated terms already accepted from this query
                    int duplicate = 0;
                    for (int q = 0; q < valid_query_terms; q++) {
                        if (strcmp(query_words[q], word_buffer) == 0) {
                            duplicate = 1;
                            break;
                        }
                    }
                    if (!duplicate) {
                        // remember this unique searchable term
                        strcpy(query_words[valid_query_terms], word_buffer);
                        is_wildcard_query[valid_query_terms] = has_wildcard; // Save the wildcard flag!
                        valid_query_terms++;
                    }
                }
            }
            if (ch == '\0') {
                // the null terminator means the tokenizer is finished
                break;
            }
        }
    }

    // stop now if the query had only stopwords or non-letters
    if (valid_query_terms == 0) {
        printf("Query contains no valid searchable terms.\n");
        return;
    }

    // allocate one score, match count, and matched-name text per document
    double *doc_scores = calloc(doc_count, sizeof(double));
    int *matched_counts = calloc(doc_count, sizeof(int));
    char (*matched_names)[256] = calloc(doc_count, sizeof(*matched_names));

    if (doc_scores == NULL || matched_counts == NULL || matched_names == NULL) {
        printf("Error: Out of memory during search.\n");
        // free any allocations that succeeded before the combined failure
        free(doc_scores);
        free(matched_counts);
        free(matched_names);
        return;
    }

    // Process each unique query term
    for (int q = 0; q < valid_query_terms; q++) {
        
        // CASE A: Wildcard Search (e.g., "energ*")
        if (is_wildcard_query[q]) {
            // Loop through all entries in the inverted index vocabulary
            for (int v_idx = 0; v_idx < vocab_count; v_idx++) {
                // Check if the indexed term starts with our query prefix
                if (strncmp(vocab[v_idx].term, query_words[q], strlen(query_words[q])) == 0) {
                    
                    if (vocab[v_idx].doc_freq > 0) {
                        double idf = log((double)doc_count / (double)vocab[v_idx].doc_freq) + 1.0;

                        PostingNode *p = vocab[v_idx].postings;
                        while (p != NULL) {
                            int arr_idx = (*p).doc_id - 1;
                            if (arr_idx >= 0 && arr_idx < doc_count) {
                                double tf = (double)(*p).term_freq / (double)docs[arr_idx].total_terms;
                                doc_scores[arr_idx] += (tf * idf) * 100.0;

                                if (matched_counts[arr_idx] > 0) {
                                    strcat(matched_names[arr_idx], ", ");
                                }
                                strcat(matched_names[arr_idx], vocab[v_idx].term);
                                matched_counts[arr_idx]++;
                            }
                            p = (*p).next;
                        }
                    }
                }
            }
        } 
        // CASE B: Standard Exact Search (e.g., "energy")
        else {
            int vocab_idx = find_term_index(vocab, vocab_count, query_words[q]);

            if (vocab_idx != -1 && vocab[vocab_idx].doc_freq > 0) {
                double idf = log((double)doc_count / (double)vocab[vocab_idx].doc_freq) + 1.0;

                PostingNode *p = vocab[vocab_idx].postings;
                while (p != NULL) {
                    int arr_idx = (*p).doc_id - 1;
                    if (arr_idx >= 0 && arr_idx < doc_count) {
                        double tf = (double)(*p).term_freq / (double)docs[arr_idx].total_terms;
                        doc_scores[arr_idx] += (tf * idf) * 100.0;

                        if (matched_counts[arr_idx] > 0) {
                            strcat(matched_names[arr_idx], ", ");
                        }
                        strcat(matched_names[arr_idx], query_words[q]);
                        matched_counts[arr_idx]++;
                    }
                    p = (*p).next;
                }
            }
        }
    }

    // count how many documents contain at least one query term
    int total_matches = 0;
    for (int i = 0; i < doc_count; i++) {
        if (matched_counts[i] > 0) {
            total_matches++;
        }
    }

    // return cleanly if no document matched the query
    if (total_matches == 0) {
        printf("No documents matched your query.\n");
        free(doc_scores);
        free(matched_counts);
        free(matched_names);
        return;
    }

    // allocate the final compact result array
    SearchResult *results = malloc(total_matches * sizeof(SearchResult));
    if (results == NULL) {
        printf("Error: Out of memory storing results.\n");
        free(doc_scores);
        free(matched_counts);
        free(matched_names);
        return;
    }

    // copy only matching documents into the result array
    int r_idx = 0;
    for (int i = 0; i < doc_count; i++) {
        if (matched_counts[i] > 0) {
            results[r_idx].doc_id = docs[i].doc_id;
            results[r_idx].score = doc_scores[i];
            results[r_idx].matched_count = matched_counts[i];
            strcpy(results[r_idx].matched_list, matched_names[i]);
            r_idx++;
        }
    }

    // rank the compact result array using the sorting rules
    sort_results(results, total_matches);

    // never request more rows than the number of actual matches
    int results_to_show = (total_matches < top_k) ? total_matches : top_k;

    // print the query and a simple table header
    printf("\nSearch query: %s\n", raw_query);
    printf("Top %d results (out of %d matching documents):\n", results_to_show, total_matches);
    printf("%-6s %-42s %-10s %s\n", "Rank", "File", "Score", "Matched Terms");
    printf("----------------------------------------------------------------------------------\n");

    // print each selected result in rank order
    for (int rank = 0; rank < results_to_show; rank++) {
        int arr_idx = results[rank].doc_id - 1;
        printf("%-6d %-42s %-10.2f %s\n",
               rank + 1,
               docs[arr_idx].filepath,
               results[rank].score,
               results[rank].matched_list);
    }

    // release temporary search allocations
    free(results);
    free(doc_scores);
    free(matched_counts);
    free(matched_names);
}

// prints a text-based horizontal bar chart of the most frequent terms (up to top_n)
// pass target_doc_id = -1 for collection-wide frequencies, or a doc_id (1..N) for one document
void print_term_frequency_summaries(const char *title, VocabEntry *vocab, int vocab_count,
                                int target_doc_id, int top_n) {
    if (top_n > 10) {
        top_n = 10;
    }

    char top_terms[10][MAX_WORD_LEN];
    int top_freqs[10] = {0};

    // scan every word in the inverted index without modifying vocab
    for (int v = 0; v < vocab_count; v++) {
        int freq = 0;
        PostingNode *p = vocab[v].postings;

        while (p != NULL) {
            if (target_doc_id == -1 || (*p).doc_id == target_doc_id) {
                freq += (*p).term_freq;
            }
            p = (*p).next;
        }

        if (freq <= 0) {
            continue;
        }

        // insert into top_terms/top_freqs if this term ranks among the highest counts
        int pos = -1;
        for (int k = 0; k < top_n; k++) {
            if (freq > top_freqs[k] ||
               (freq == top_freqs[k] && top_freqs[k] > 0 && strcmp(vocab[v].term, top_terms[k]) < 0)) {
                pos = k;
                break;
            }
        }

        if (pos != -1) {
            for (int shift = top_n - 1; shift > pos; shift--) {
                top_freqs[shift] = top_freqs[shift - 1];
                strcpy(top_terms[shift], top_terms[shift - 1]);
            }
            top_freqs[pos] = freq;
            strcpy(top_terms[pos], vocab[v].term);
        }
    }

    printf("\n--- %s ---\n", title);
    if (top_freqs[0] == 0) {
        printf("No indexed terms available to display.\n");
        return;
    }

    int max_freq = top_freqs[0];
    int max_bar_width = 25;

    for (int i = 0; i < top_n && top_freqs[i] > 0; i++) {
        int bar_len = (top_freqs[i] * max_bar_width) / max_freq;
        if (bar_len == 0) {
            bar_len = 1;
        }

        printf("%-15s | ", top_terms[i]);
        for (int b = 0; b < bar_len; b++) {
            putchar('#');
        }
        printf(" (%d)\n", top_freqs[i]);
    }
}

// displays collection and inverted index statistics (Option 4)
void show_statistics(Document *docs, int doc_count, long total_terms,
                     int index_built, VocabEntry *vocab, int vocab_count, long total_postings) {
    int max_idx = 0;
    int min_idx = 0;

    for (int i = 1; i < doc_count; i++) {
        if (docs[i].total_terms > docs[max_idx].total_terms) {
            max_idx = i;
        }
        if (docs[i].total_terms < docs[min_idx].total_terms) {
            min_idx = i;
        }
    }

    double avg_terms = (doc_count > 0) ? ((double)total_terms / (double)doc_count) : 0.0;

    printf("\n=== Collection & Index Statistics ===\n");
    printf("Total Documents Loaded : %d\n", doc_count);
    printf("Total Searchable Terms : %ld\n", total_terms);
    printf("Average Terms / Doc    : %.2f\n", avg_terms);
    printf("Longest Document       : [ID %d] %s (%d terms)\n",
           docs[max_idx].doc_id, docs[max_idx].filepath, docs[max_idx].total_terms);
    printf("Shortest Document      : [ID %d] %s (%d terms)\n",
           docs[min_idx].doc_id, docs[min_idx].filepath, docs[min_idx].total_terms);

    printf("\n--- Inverted Index Statistics ---\n");
    if (index_built) {
        double avg_postings = (vocab_count > 0) ? ((double)total_postings / (double)vocab_count) : 0.0;
        printf("Unique Indexed Terms   : %d\n", vocab_count);
        printf("Total Posting Entries  : %ld\n", total_postings);
        printf("Average Docs / Term    : %.2f\n", avg_postings);
        // visual summary of top 10 terms across the entire collection
        print_term_frequency_summaries("Top 10 Collection Terms (Visual Summary)", vocab, vocab_count, -1, 10);
    } 
    else {
        printf("Index Status           : Not built yet (run Option 2 first).\n");
    }
}

// displays document details and a text preview for a chosen document ID (Option 6)
void view_document(Document *docs, int doc_count, int index_built, VocabEntry *vocab, int vocab_count) {
    char input[50];
    printf("Enter Document ID to view (1-%d): ", doc_count);

    if (fgets(input, sizeof(input), stdin) == NULL) {
        return;
    }

    int target_id = parse_non_negative_int(input);
    if (target_id < 1 || target_id > doc_count) {
        printf("Invalid Document ID. Please enter a number between 1 and %d.\n", doc_count);
        return;
    }

    int idx = target_id - 1;
    printf("\n=== Document Details ===\n");
    printf("Document ID      : %d\n", docs[idx].doc_id);
    printf("File Path        : %s\n", docs[idx].filepath);
    printf("Searchable Terms : %d\n", docs[idx].total_terms);
    if (index_built) {
        printf("Unique Terms     : %d\n", docs[idx].unique_terms);
    }
    printf("--- Content Preview ---\n");

    FILE *fp = fopen(docs[idx].filepath, "r");
    if (fp == NULL) {
        printf("Error: Could not open '%s'.\n", docs[idx].filepath);
        return;
    }

    int ch;
    int chars_printed = 0;
    while ((ch = fgetc(fp)) != EOF && chars_printed < 1000) {
        putchar(ch);
        chars_printed++;
    }

    if (ch != EOF) {
        printf("\n... [Preview truncated at 1000 characters]");
    }
    printf("\n-----------------------\n");
    fclose(fp);
    // visual summary of top 5 terms inside this specific document
    if (index_built) {
        print_term_frequency_summaries("Top 5 Terms in This Document", vocab, vocab_count, docs[idx].doc_id, 5);
    }
    else {
        printf("Tip: Build the inverted index (Option 2) to also view this document's term-frequency chart.\n");
    }
}

// exports collection, index, and document summary statistics to report.txt (Option 7)
void save_report(const char *report_filename, Document *docs, int doc_count, long total_terms,
                 int index_built, int vocab_count, long total_postings) {
    FILE *fp = fopen(report_filename, "w");
    if (fp == NULL) {
        printf("Error: Could not create report file '%s'.\n", report_filename);
        return;
    }

    double avg_terms = (doc_count > 0) ? ((double)total_terms / (double)doc_count) : 0.0;

    fprintf(fp, "============================================================\n");
    fprintf(fp, "DOCUMENT SEARCH & INFORMATION RETRIEVAL SYSTEM REPORT\n");
    fprintf(fp, "============================================================\n\n");

    fprintf(fp, "1. COLLECTION STATISTICS\n");
    fprintf(fp, "------------------------------------------------------------\n");
    fprintf(fp, "Total Documents Loaded : %d\n", doc_count);
    fprintf(fp, "Total Searchable Terms : %ld\n", total_terms);
    fprintf(fp, "Average Terms / Doc    : %.2f\n\n", avg_terms);

    fprintf(fp, "2. INVERTED INDEX STATISTICS\n");
    fprintf(fp, "------------------------------------------------------------\n");
    if (index_built) {
        double avg_postings = (vocab_count > 0) ? ((double)total_postings / (double)vocab_count) : 0.0;
        fprintf(fp, "Unique Indexed Terms   : %d\n", vocab_count);
        fprintf(fp, "Total Posting Entries  : %ld\n", total_postings);
        fprintf(fp, "Average Docs / Term    : %.2f\n\n", avg_postings);
    } else {
        fprintf(fp, "Index Status           : Not built yet\n\n");
    }

    fprintf(fp, "3. DOCUMENT SUMMARY\n");
    fprintf(fp, "------------------------------------------------------------\n");
    fprintf(fp, "%-8s %-42s %-14s %-14s\n", "Doc ID", "File Path", "Total Terms", "Unique Terms");
    fprintf(fp, "------------------------------------------------------------------------------\n");
    for (int i = 0; i < doc_count; i++) {
        fprintf(fp, "%-8d %-42s %-14d %-14d\n",
                docs[i].doc_id,
                docs[i].filepath,
                docs[i].total_terms,
                docs[i].unique_terms);
    }

    fclose(fp);
    printf("Report successfully saved to '%s'.\n", report_filename);
}

// starts the program, runs the menu, and cleans up all allocated memory
int main(void) {
    // reserve storage for the largest allowed document collection
    Document *docs = malloc(MAX_DOCS * sizeof(Document));
    if (docs == NULL) {
        printf("Error: Could not allocate memory for documents.\n");
        return 1;
    }

    // the vocabulary starts empty and grows as terms are indexed
    VocabEntry *vocab = NULL;
    int vocab_count = 0;
    int vocab_capacity = 0;

    // track collection, index, and menu state
    int doc_count = 0;
    long total_terms = 0;
    long total_postings = 0;
    int docs_loaded = 0;
    int index_built = 0;
    int top_k = 5;
    int running = 1;

    // reused input buffer for menu choices, searches, and settings
    char input[MAX_QUERY_LEN];

    // keep showing the menu until the user chooses exit
    while (running) {
        // print the available menu actions and the current result count
        printf("\n=== Document Search & Information Retrieval System ===\n");
        printf("1. Load Document Collection\n");
        printf("2. Build Inverted Index\n");
        printf("3. Search Query\n");
        printf("4. Show Statistics\n");
        printf("5. Set Top Results Count (Current: %d)\n", top_k);
        printf("6. View Document\n");
        printf("7. Save Report\n");
        printf("8. Save Inverted Index\n");
        printf("9. Load Inverted Index\n");
        printf("0. Exit\n");
        printf("Select an option: ");

        // fgets gives one line; EOF or read failure also ends the loop
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }

        // menu choices must be non-negative integers
        int choice = parse_non_negative_int(input);

        switch (choice) {
            case 0:
                // setting this flag stops the menu loop
                running = 0;
                break;

            case 1:
                // loading twice could otherwise duplicate documents
                if (docs_loaded) {
                    printf("Document collection is already loaded (%d documents).\n", doc_count);
                    break;
                }

                {
                    char folder_path[MAX_PATH_LEN];
                    printf("Enter corpus folder name or path (or press Enter for 'corpus'): ");
                    if (fgets(folder_path, sizeof(folder_path), stdin) != NULL) {
                        folder_path[strcspn(folder_path, "\r\n")] = '\0';
                        if (folder_path[0] == '\0') {
                            strcpy(folder_path, "corpus");
                        }
                    } else {
                        strcpy(folder_path, "corpus");
                    }

                    // generate filelist.txt first
                    int found = create_filelist(folder_path, "filelist.txt");
                    if (found == 0) {
                        printf("No valid files found in '%s'.\n", folder_path);
                        break;
                    }
                }

                printf("Loading documents from 'filelist.txt'...\n");
                doc_count = load_document_collection("filelist.txt", docs, &total_terms);
                if (doc_count > 0) {
                    // remember that loading succeeded and report the result
                    docs_loaded = 1;
                    printf("Collection loaded: %d documents, %ld total searchable terms.\n",
                           doc_count, total_terms);
                }
                break;

            case 2:
                // documents must exist before an index can be built
                if (!docs_loaded) {
                    printf("Please load the document collection first (Option 1).\n");
                    break;
                }
                // rebuilding could duplicate postings and document frequencies
                if (index_built) {
                    printf("Inverted index is already built (%d unique terms).\n", vocab_count);
                    break;
                }
                printf("Building inverted index...\n");
                build_inverted_index(docs, doc_count, &vocab, &vocab_count, &vocab_capacity, &total_postings);
                // only mark the index ready after the build function completes
                index_built = 1;
                printf("Index built successfully: %d documents, %ld total terms, %d unique terms (%ld posting nodes).\n",
                       doc_count, total_terms, vocab_count, total_postings);
                break;

            case 3:
                // searching requires a completed inverted index
                if (!index_built) {
                    printf("Please build the inverted index first (Option 2).\n");
                    break;
                }
                printf("Enter search query: ");
                if (fgets(input, sizeof(input), stdin) != NULL) {
                    // remove the newline before passing the query to the search function
                    input[strcspn(input, "\r\n")] = '\0';
                    search_query(input, docs, doc_count, vocab, vocab_count, top_k);
                }
                break;

            /* this temporarily disabled option could inspect one term's postings
            case 4:
                if (!index_built) {
                    printf("Please build the inverted index first (Option 2).\n");
                    break;
                }
                printf("Enter a term to inspect: ");
                if (fgets(input, sizeof(input), stdin) != NULL) {
                    input[strcspn(input, "\r\n")] = '\0';
                    inspect_term_postings(input, vocab, vocab_count);
                }
                break;*/

            case 4:
                if (!docs_loaded) {
                    printf("Please load the document collection first (Option 1).\n");
                    break;
                }
                show_statistics(docs, doc_count, total_terms, index_built, vocab, vocab_count, total_postings);
                break;

            case 5:
                printf("Enter number of top results to display (e.g., 5 or 10): ");
                if (fgets(input, sizeof(input), stdin) != NULL) {
                    // parse the requested result count as a non-negative integer
                    int new_k = parse_non_negative_int(input);
                    if (new_k > 0) {
                        // a positive value replaces the existing top-k setting
                        top_k = new_k;
                        printf("Top results display count set to %d.\n", top_k);
                    } else {
                        // zero and negative or malformed values are rejected
                        printf("Invalid number.\n");
                    }
                }
                break;

            case 6:
                if (!docs_loaded) {
                    printf("Please load the document collection first (Option 1).\n");
                    break;
                }
                view_document(docs, doc_count, index_built, vocab, vocab_count);
                break;

            case 7:
                if (!docs_loaded) {
                    printf("Please load the document collection first (Option 1).\n");
                    break;
                }
                save_report("report.txt", docs, doc_count, total_terms, index_built, vocab_count, total_postings);
                break;

            case 8:
                if (!index_built) {
                    printf("Please build the inverted index first (Option 2).\n");
                    break;
                }
                if (save_index("index.dat", docs, doc_count, total_terms, vocab, vocab_count)) {
                    printf("Inverted index saved to 'index.dat'.\n");
                }
                break;

            case 9:
                if (index_built) {
                    free_index(vocab, vocab_count);
                    vocab = NULL;
                    vocab_count = 0;
                    vocab_capacity = 0;
                    index_built = 0;
                    docs_loaded = 0;
                }
                if (load_index("index.dat", docs, &doc_count, &total_terms,
                            &vocab, &vocab_count, &vocab_capacity, &total_postings)) {
                    docs_loaded = 1;
                    index_built = 1;
                    printf("Loaded index: %d documents, %d unique terms.\n", doc_count, vocab_count);
                }
                break;

            default:
                // keep the menu running and explain the allowed options
                printf("Invalid option. Please choose 0-9.\n");
                break;
        }
    }

    // free the posting lists and vocabulary only after the menu ends
    free_index(vocab, vocab_count);
    // free the preallocated document array
    free(docs);
    printf("Memory freed cleanly. Goodbye!\n");
    return 0;
}
