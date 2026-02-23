#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <ctype.h>

#define MAX_WORDS 10000
#define MAX_WORD_LENGTH 100
typedef struct {
    char word[MAX_WORD_LENGTH];
    int count;
} WordEntry;


WordEntry words[MAX_WORDS];
int word_count = 0;
pthread_mutex_t lock;
typedef struct {
    char *text;
    long start;
    long end;
    int thread_id;
} ThreadData;

void add_word(char *word) {
    pthread_mutex_lock(&lock);
    if (word_count >= MAX_WORDS) {
        fprintf(stderr, "Warning: Maximum word limit reached (%d)\n", MAX_WORDS);
        pthread_mutex_unlock(&lock);
        return;
    }

    for (int i = 0; i < word_count; i++) { 
        if (strcmp(words[i].word, word) == 0) {
            words[i].count++;
            pthread_mutex_unlock(&lock);
            return;
        }
    }
    strcpy(words[word_count].word, word);
    words[word_count].count = 1;
    word_count++;
    
    pthread_mutex_unlock(&lock);
}
void *process_text(void *arg) {
    ThreadData *data = (ThreadData *)arg;
    char word[MAX_WORD_LENGTH];
    int position = 0;
    long start = data->start;
    
    
    if (start > 0) {
       
        while (start < data->end && isalnum(data->text[start])) {
            start++;
        }
        
        while (start < data->end && !isalnum(data->text[start])) {
            start++;
        }
    }
    for (long i = start; i < data->end; i++) {
        char c = data->text[i];
        
        if (isalnum(c)) {
            if (position < MAX_WORD_LENGTH - 1) {
                word[position++] = tolower(c);
            }
        } else {
            if (position > 0) {
                word[position] = '\0';
                add_word(word);
                position = 0;
            }
        }
    }
    if (position > 0) {
        word[position] = '\0';
        add_word(word);
    }
    
    return NULL;
}
int compare_words(const void *a, const void *b) {
    return strcmp(((WordEntry *)a)->word, ((WordEntry *)b)->word);
}
int compare_frequency(const void *a, const void *b) {
    int count_diff = ((WordEntry *)b)->count - ((WordEntry *)a)->count;
    if (count_diff != 0) return count_diff;
    return strcmp(((WordEntry *)a)->word, ((WordEntry *)b)->word);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s <filename> <number_of_threads>\n", argv[0]);
        printf("Example: %s input.txt 4\n", argv[0]);
        return 1;
    }
    
    char *filename = argv[1];
    int num_threads = atoi(argv[2]);
    if (num_threads <= 0) {
        printf("Error: Number of threads must be positive\n");
        return 1;
    }
    FILE *file = fopen(filename, "r");
    if (!file) {
        printf("Error: Cannot open file '%s'\n", filename);
        return 1;
    }
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);
    
    if (file_size == 0) {
        printf("Error: File is empty\n");
        fclose(file);
        return 1;
    }
    char *buffer = (char *)malloc(file_size + 1);
    if (!buffer) {
        printf("Error: Memory allocation failed\n");
        fclose(file);
        return 1;
    }
    
    size_t bytes_read = fread(buffer, 1, file_size, file);
    buffer[bytes_read] = '\0';
    fclose(file);
    
    printf("Processing file '%s' (%ld bytes) with %d thread(s)...\n", 
           filename, file_size, num_threads);
    if (pthread_mutex_init(&lock, NULL) != 0) {
        printf("Error: Mutex initialization failed\n");
        free(buffer);
        return 1;
    }
    pthread_t *threads = (pthread_t *)malloc(num_threads * sizeof(pthread_t));
    ThreadData *thread_data = (ThreadData *)malloc(num_threads * sizeof(ThreadData));
    
    if (!threads || !thread_data) {
        printf("Error: Memory allocation failed\n");
        free(buffer);
        pthread_mutex_destroy(&lock);
        return 1;
    }
    
    long slice_size = file_size / num_threads;
    for (int i = 0; i < num_threads; i++) {
        thread_data[i].text = buffer;
        thread_data[i].start = i * slice_size;
        thread_data[i].end = (i == num_threads - 1) ? file_size : (i + 1) * slice_size;
        thread_data[i].thread_id = i;
        
        if (pthread_create(&threads[i], NULL, process_text, &thread_data[i]) != 0) {
            printf("Error: Failed to create thread %d\n", i);
            free(buffer);
            free(threads);
            free(thread_data);
            pthread_mutex_destroy(&lock);
            return 1;
        }
    }
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
    }
    
    printf("Processing complete. Found %d unique words.\n", word_count);
    

    qsort(words, word_count, sizeof(WordEntry), compare_words);

    FILE *output = fopen("result.txt", "w");
    if (!output) {
        printf("Error: Cannot create output file 'result.txt'\n");
        free(buffer);
        free(threads);
        free(thread_data);
        pthread_mutex_destroy(&lock);
        return 1;
    }
    
    fprintf(output, "Word Frequency Count\n");
    fprintf(output, "====================\n\n");
    
    for (int i = 0; i < word_count; i++) {
        fprintf(output, "%s: %d\n", words[i].word, words[i].count);
    }
    
    fclose(output);
    printf("Results written to 'result.txt'\n");
    free(buffer);
    free(threads);
    free(thread_data);
    pthread_mutex_destroy(&lock);
    
    return 0;
}
