#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define WAY_NUM 4       // N-wayのN
#define CACHE_NUM 2
#define L1_BLOCK_NUM 32 // 2^5
#define L1_SET_NUM (L1_BLOCK_NUM / WAY_NUM) // 16セット
#define L2_BLOCK_NUM 256 // 2^8

//キャッシュライン
typedef struct{
    //int index;
    int valid;
    int tag;
    int data;
    unsigned int lru_counter;
} CacheLine;

//セットアソシアティブで使うかも
typedef struct{
    CacheLine *line;
} Cacheset;

//キャッシュ全体
typedef struct{
    Cacheset *sets;
    int way_num;
    int set_num;
} Cache;


void init_cache(Cache *cache, int set_num, int way_num){

    cache->set_num = set_num;
    cache->way_num = way_num;
    cache->sets = malloc(sizeof(Cacheset)*set_num);
    for(int i=0; i<set_num; i++){
        cache->sets[i].line = malloc(sizeof(CacheLine)*way_num);
        for(int j=0; j<way_num; j++){
            cache->sets[i].line[j].data = 0;
            cache->sets[i].line[j].valid = 0;
            cache->sets[i].line[j].tag = 0;
            cache->sets[i].line[j].lru_counter = 0;
        }           
        //printf("debug\n");
    } 
}

void free_cache(Cache* cache) {
    for(int i=0; i<CACHE_NUM; i++){
        for(int j=0; j<cache[i].set_num; j++){
            free(cache[i].sets[j].line);
        }
        free(cache[i].sets);
    }
}

void update_lru_counter(Cacheset* target_set, int access_way, int way_num){

    for(int i=0; i< way_num; i++){
        if(target_set->line[i].valid) target_set->line[i].lru_counter++;
    }
    target_set->line[access_way].lru_counter = 0;
}

int find_lru_way(Cacheset *target_set, int way_num){

    int line_index=0;
    unsigned int max_lru = target_set->line[0].lru_counter;
    for(int i=1; i<way_num; i++){
        if(max_lru < target_set->line[i].lru_counter){
            max_lru = target_set->line[i].lru_counter;
            line_index = i;
        }
    }

    return line_index;
}

int access_cache_nway(Cache cache[], int address, int *data, int is_store){

    int offset = 2;
    int index_bit = (cache->set_num > 1) ? log2(cache->set_num) : 0; 
    int set_index_mask = cache->set_num - 1;
    int set_index = (address >> offset) & set_index_mask; //indexは4bit(block数は16=2^4)でL1_SET_NUM -1=0x0F
    int tag = address >> (offset+index_bit);

    Cacheset* target_set = &cache[0].sets[set_index];
    int way_num = cache->way_num;

    for(int i=0; i<way_num; i++){
        //cache hit
        if(target_set->line[i].tag==tag && target_set->line[i].valid){
            if(is_store){
                target_set->line[i].data = *data;
            }else{
                *data = target_set->line[i].data;
            }
            update_lru_counter(target_set, i, way_num);
            return 1;
        }
    }

    //cache miss(exist blank set)
    for (int i = 0; i < way_num; i++) {
        if (!target_set->line[i].valid) {
            // 空きウェイが見つかった場合
            target_set->line[i].valid = 1;
            target_set->line[i].tag = tag;
            if (is_store) {
                target_set->line[i].data = *data;
            }
            update_lru_counter(target_set, i, way_num);
            return 0; // ミス
        }
    }

    //cache miss(not exist any blank set)
    int way_to_replace = find_lru_way(target_set, way_num);
    target_set->line[way_to_replace].tag = tag;
    target_set->line[way_to_replace].valid = 1;
    if (is_store) {
        target_set->line[way_to_replace].data = *data;
    }
    update_lru_counter(target_set, way_to_replace, way_num);

    return 0;
}

int store_word(Cache cache[], int address, int data){
    
    return access_cache_nway(cache, address, &data, 1);
}

int load_word(Cache cache[], int address, int *data){
  
    return access_cache_nway(cache, address, data, 0);
}

int main(){

    Cache caches[2];
    int hit_num=0;
    
    printf("init all cache\n");
    init_cache(&caches[0], L1_SET_NUM, WAY_NUM);
    init_cache(&caches[1], L2_BLOCK_NUM, 1);
    printf("Complete init\n");

    unsigned int test_address[] = {
        0x0000, 0x0080, 0x0100, 0x0180, // Set 0の4ウェイを埋める (4-wayの場合)
        0x0000,                         // ヒット
        0x0200,                         // ミス -> Set 0 のLRU (0x0080)が置き換えられる
        0x0080                          // ミス -> さっき追い出されたため
    };

    int test_size = sizeof(test_address)/sizeof(test_address[0]);

    printf("\n--- Cache Access Simulation ---\n");
    for (int i = 0; i < test_size; i++) {
        int data_to_store = i * 10;
        printf("Accessing 0x%04X: ", test_address[i]);
        if (store_word(&caches[0], test_address[i], data_to_store)) {
            hit_num++;
            printf("Hit\n");
        } else {
            printf("Miss\n");
        }
    }
    printf("-----------------------------\n");
    printf("Total hits: %d / %d  (Hit Rate: %.2f%%)\n", hit_num, test_size, (double)hit_num / test_size * 100.0);

    // メモリ解放
    free_cache(caches);


    return 0;
}