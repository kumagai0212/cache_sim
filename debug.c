// write back policy
// 32bit instruction
// exclusive(non-inclusive)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// ★★★ 重要 ★★★
// トレースファイルに含まれる最大アドレスをカバーできる値を設定してください。
// 例えば、最大アドレスが 0xFFFFF (約1M) の場合は、20を設定します。
#define NEW_ADDRESS_BITS 31
#define MAIN_MEMORY_SIZE (1 << NEW_ADDRESS_BITS)
#define ADDRESS_SPACE_LIMIT (1 << NEW_ADDRESS_BITS)

#define DATA_WIDTH 128
#define BLOCK_BYTE (DATA_WIDTH/8)
#define CACHE_NUM 2

//L1 setting
#define L1_TOTAL_SIZE (32*1024)
#define L1_TOTAL_BLOCKS (L1_TOTAL_SIZE/BLOCK_BYTE)

//L2 setting
#define L2_WAY_NUM 4
#define L2_TOTAL_SIZE (128*1024)
#define L2_BLOCK_NUM (L2_TOTAL_SIZE/BLOCK_BYTE)
#define L2_SET_NUM (L2_BLOCK_NUM / L2_WAY_NUM)

int *main_memory;

long long l1_hit=0;
long long l2_hit=0;
long long l2_access=0;

//キャッシュライン
typedef struct{
    int valid;
    unsigned int tag;
    int data[BLOCK_BYTE/sizeof(int)];
    int dirty;
    unsigned int lru_counter;
} CacheLine;

//セットアソシアティブ
typedef struct{
    CacheLine *line;
} Cacheset;

//キャッシュ全体
typedef struct{
    Cacheset *sets;
    int way_num;
    int set_num;
    int index_bits;
    int offset_bit;
} Cache;


void init_cache(Cache *cache, int set_num, int way_num){
    cache->offset_bit = log2(BLOCK_BYTE);
    cache->set_num = set_num;
    cache->way_num = way_num;
    cache->sets = malloc(sizeof(Cacheset) * (size_t)set_num);
    if (cache->sets == NULL) {
        fprintf(stderr, "Error: Failed to allocate memory for cache sets.\n");
        exit(1);
    }

    cache->index_bits = (set_num > 1) ? (int)log2(set_num) : 0;
    for(int i=0; i<set_num; i++){
        cache->sets[i].line = malloc(sizeof(CacheLine) * (size_t)way_num);
        if (cache->sets[i].line == NULL) {
            fprintf(stderr, "Error: Failed to allocate memory for cache lines.\n");
            exit(1);
        }
        for(int j=0; j<way_num; j++){
            for(int w=0; w<BLOCK_BYTE/sizeof(int); w++){
                cache->sets[i].line[j].data[w] = 0;
            }
            cache->sets[i].line[j].valid = 0;
            cache->sets[i].line[j].tag = 0;
            cache->sets[i].line[j].dirty = 0;
            cache->sets[i].line[j].lru_counter = 0;
        }
    }
}

void free_cache_level_memory(Cache* cache) {
    if (cache == NULL || cache->sets == NULL) return;
    for (int i = 0; i < cache->set_num; i++) {
        free(cache->sets[i].line);
    }
    free(cache->sets);
}

void update_lru_counter(Cacheset* target_set, int access_way, int way_num){
    for(int i=0; i< way_num; i++){
        if(target_set->line[i].valid) target_set->line[i].lru_counter++;
    }
    target_set->line[access_way].lru_counter = 0;
}

int find_lru_way(Cacheset *target_set, int way_num){
    for(int i=0; i<way_num; i++){
        if(!target_set->line[i].valid){
            return i;
        }
    }

    int lru_way_index = 0;
    unsigned int max_lru_val = target_set->line[0].lru_counter;
    for(int i=1; i<way_num; i++){
        if(target_set->line[i].lru_counter > max_lru_val){
            max_lru_val = target_set->line[i].lru_counter;
            lru_way_index = i;
        }
    }
    return lru_way_index;
}


int access_cache_nway(Cache cache[], int target, unsigned int address, int *data, int is_store){
    if (target >= CACHE_NUM) {
        unsigned int word_address = address / sizeof(int);

        // ★★★ ここで範囲外アクセスをチェック ★★★
        if (word_address >= (MAIN_MEMORY_SIZE / sizeof(int))) {
            fprintf(stderr, "\n--- FATAL: Memory Access Out of Bounds ---\n");
            fprintf(stderr, "Attempted to access address 0x%x (word: %u).\n", address, word_address);
            fprintf(stderr, "Main memory is only %d bytes (words: 0 to %lu).\n", MAIN_MEMORY_SIZE, (unsigned long)(MAIN_MEMORY_SIZE / sizeof(int)) - 1);
            fprintf(stderr, "Please increase NEW_ADDRESS_BITS to cover the max address in your trace file.\n");
            exit(1);
        }

        if (is_store) {
            main_memory[word_address] = *data;
        } else {
            *data = main_memory[word_address];
        }
        return 0;
    }

    if(target==1) l2_access++;

    int offset_bits = cache[target].offset_bit;
    int index_bits = cache[target].index_bits;
    int set_index_mask = cache[target].set_num - 1;
    int set_index = (cache[target].set_num > 1) ? (address >> offset_bits) & set_index_mask : 0;
    unsigned int tag = address >> (offset_bits + index_bits);
    int word_offset_in_block = (address % BLOCK_BYTE) / sizeof(int);

    Cacheset* target_set = &cache[target].sets[set_index];
    int way_num = cache[target].way_num;

    for(int i=0; i<way_num; i++){
        if(target_set->line[i].valid && target_set->line[i].tag == tag){
            if(is_store){
                target_set->line[i].data[word_offset_in_block] = *data;
                target_set->line[i].dirty = 1;
            } else {
                *data = target_set->line[i].data[word_offset_in_block];
            }
            update_lru_counter(target_set, i, way_num);
            if(target==0) l1_hit++;
            else l2_hit++;
            return 1;
        }
    }

    int way_to_replace = find_lru_way(target_set, way_num);
    CacheLine *replace_line = &target_set->line[way_to_replace];

    if(replace_line->valid && replace_line->dirty){
        unsigned int replace_address = (replace_line->tag << (index_bits + offset_bits)) | ((unsigned int)set_index << offset_bits);
        for(int i=0; i<BLOCK_BYTE/sizeof(int); i++){
            unsigned int word_addr_to_write = replace_address + (i * sizeof(int));
            access_cache_nway(cache, target + 1, word_addr_to_write, &replace_line->data[i], 1);
        }
    }

    unsigned int block_aligned_address = address & ~(BLOCK_BYTE-1);
    int fetched_block[BLOCK_BYTE/sizeof(int)];
    for(int i=0; i<BLOCK_BYTE/sizeof(int); i++){
        unsigned int word_addr_to_fetch = block_aligned_address + (i*sizeof(int));
        access_cache_nway(cache, target+1, word_addr_to_fetch, &fetched_block[i], 0);
    }

    memcpy(replace_line->data, fetched_block, BLOCK_BYTE);
    replace_line->tag = tag;
    replace_line->valid = 1;
    if (is_store) {
        replace_line->data[word_offset_in_block] = *data;
        replace_line->dirty = 1;
    } else {
        *data = replace_line->data[word_offset_in_block];
        replace_line->dirty = 0;
    }
    update_lru_counter(target_set, way_to_replace, way_num);

    return 0;
}

int store_word(Cache cache[], unsigned int address, int data){
    return access_cache_nway(cache, 0, address, &data, 1);
}

int load_word(Cache cache[], unsigned int address, int *data){
    return access_cache_nway(cache, 0, address, data, 0);
}


int main(int argc, char** argv){

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <trace_file>\n", argv[0]);
        return 1;
    }
    const char* trace_filename = argv[1];

    FILE* fp = fopen(trace_filename, "r");
    if(fp == NULL){
        fprintf(stderr, "Error: Could not open file '%s'\n", trace_filename);
        return 1;
    }

    Cache caches[CACHE_NUM];
    clock_t start, end;

    printf("L1_Way,L1_Sets,L1_Hit_Rate,L2_Hit_Rate,Execution_Time_ms\n");

    for (int l1_way_num = 1; l1_way_num <= L1_TOTAL_BLOCKS; l1_way_num *= 2) {

        l1_hit=0;
        l2_hit=0;
        l2_access=0;

        if (L1_TOTAL_BLOCKS % l1_way_num != 0) continue;

        int l1_set_num = L1_TOTAL_BLOCKS / l1_way_num;

        main_memory = malloc((size_t)MAIN_MEMORY_SIZE);
        if (main_memory == NULL) {
            fprintf(stderr, "Error: Failed to allocate main memory (%d bytes).\n", MAIN_MEMORY_SIZE);
            fprintf(stderr, "Consider reducing NEW_ADDRESS_BITS.\n");
            fclose(fp);
            return 1;
        }
        init_cache(&caches[0], l1_set_num, l1_way_num);
        init_cache(&caches[1], L2_SET_NUM, L2_WAY_NUM);

        rewind(fp);

        long long total_accesses = 0;

        start = clock();

        int access_type;
        unsigned int address;
        int data;

        while(fscanf(fp, "%d,%x,%x,%*s", &access_type, &address, &data) == 3){
            if(access_type == 1){ // Store
                store_word(caches, address, data);
            } else { // Load
                load_word(caches, address, &data);
            }
            total_accesses++;
        }
        end = clock();

        double l1_hit_rate = (total_accesses > 0) ? (double)l1_hit / total_accesses * 100.0 : 0.0;
        double l2_hit_rate = (l2_access > 0) ? (double)l2_hit / l2_access * 100.0 : 0.0;
        double execution_time_ms = ((double)(end - start) / CLOCKS_PER_SEC) * 1000.0;
        printf("%d,%d,%.2f,%.2f,%.2f\n", l1_way_num, l1_set_num, l1_hit_rate, l2_hit_rate, execution_time_ms);

        free_cache_level_memory(&caches[0]);
        free_cache_level_memory(&caches[1]);
        free(main_memory);
    }

    fclose(fp);

    return 0;
}
