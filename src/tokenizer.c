#include <ctype.h>
#include "tokenizer.h"


//change char in string to lowercase
void to_lowercase(char *s){
    while(*s != '\0'){
        *s = tolower((unsigned char)*s);
        s++;
          
    }
}

//check wheter is letter or not, return 1 is yes, else 0
int is_token_char(char c){
    if(isalpha((unsigned char)c) != 0){                     // letters only
        return 1;
    }else {
        return 0;                                           // isalpha() wil return 0 if not alphabet
    }  

}

/* finds the next word in text, starting at *pos, and copies it into token in lowercase. 
    Returns 1 if found, 0 if no more words */

int next_token(const char *text, int *pos, char *token, int max_len){

    //1. skip seperators
    while(text[*pos] != '\0' && is_token_char(text[*pos]) == 0){        
        (*pos)++;                                                       //if not letter then skip to next *p
    }
        
    //2. check anything left
    if(text[*pos] == '\0'){
        token[0] = '\0';
        return 0;
    }

    //3. copy 
    int len = 0;
    while(text[*pos] != '\0' && is_token_char(text[*pos]) == 1){        // if it's letter
        if(len < max_len -1){
            token[len] = text[*pos];
            len++;
        }

        (*pos)++;                                                        //
    }
    token[len]= '\0';
    to_lowercase(token);
    return 1;
        
}
    
