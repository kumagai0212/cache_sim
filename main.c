#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CACHE_NUM 2
#define L1_BLOCK_NUM 32 //2^5
#define L1_TAG_BIT 25
#define L2_BLOCK_NUM 256 //2^8
#define L2_TAG_BIT 22

//キャッシュライン
typedef struct{
    //int index;
    int valid;
    int tag;
    int data;
    //int lru_counter;
} CacheLine;

//セットアソシアティブで使うかも
typedef struct{
    CacheLine *line;
} Cachelist;

//キャッシュ全体
typedef struct{
    int index;
    CacheLine *line;
} Cache;


void init_cache(Cache *cache, int block_num){

    cache->line = malloc(sizeof(CacheLine)*block_num);
    for(int j=0; j<block_num; j++){
        cache->line[j].data = 0;
        cache->line[j].valid = 0;
        cache->line[j].tag = 0;

    } 
}


int store_word(Cache cache[], int address, int data){
    
    int index_l1 = (address & 0x007C) >> 2;
    int tag_l1 = (address & 0xFF80) >> 7;
    int hit = 0;
    CacheLine* line = &cache[0].line[index_l1]; //target line

    if(line->valid==1 && line->tag==tag_l1){ //hit
        line->data = data;
        hit = 1;
    }else{ //miss
        line->valid = 1;
        line->tag = tag_l1;
        line->data = data;
    }

    return hit;
}

int load_word(Cache cache[], int address, int *data){

    int index_l1 = (address & 0x007C) >> 2;
    int tag_l1 = (address & 0xFF80) >> 7;
    int hit = 0;
    CacheLine* line = &cache[0].line[index_l1]; //target line

    if(line->valid==1 && line->tag==tag_l1){
        *data = line->data;
        hit = 1;
    }else{
        hit = 0;
    }
    
    return hit;
}

int main(){

    Cache caches[2];
    int hit_num=0;
    
    printf("init all cache\n");
    init_cache(&caches[0], L1_BLOCK_NUM);
    init_cache(&caches[1], L2_BLOCK_NUM);

    unsigned int test_address[]={
        0x0000, 0x0040, 0x8030, // それぞれ異なるインデックスにマップされる
        0x0000, // L1ヒット
        0x8040, // L1ミス (0x8000と同じインデックス, tagの不一致) -> 置き換え発生
        0x8000, // L1ミス (さっき追い出されたため)
    };

    int test_size = sizeof(test_address)/sizeof(test_address[0]);

    for(int i=0; i<test_size; i++){
        if(store_word(caches, test_address[i], 0)) hit_num++;
        printf("hit : %d\n", hit_num);
    }


    for(int i=0; i<CACHE_NUM; i++){
        free(caches[i].line);
    }

    return 0;
}