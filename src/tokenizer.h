#ifndef TOKENIZER_H
#define TOKENIZER_H

#define MAX_TOKEN_LEN 64

void to_lowercase(char *s);
int is_token_char(char c);
int next_token(const char *text, int *pos, char *token, int max_len);


#endif