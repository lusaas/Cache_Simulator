#include <iostream>
#include <cstdint>
#include <cmath>
#include <vector>
#include <list>
#include <unordered_set>

using namespace std;

class CacheLevel {
public:
    string name;
    uint32_t nsets;
    uint32_t bsize;
    uint32_t assoc;
    uint32_t capacity_bytes;
    uint32_t num_blocks;

    uint32_t index_shift; //numero de bits necessarios p offset
    uint32_t index_mask; //n_sets - 1
    uint32_t tag_shift;  //offset + bits do indice

    vector<vector<uint64_t>> sets;


    //metricas estatisticas
    uint64_t total_accesses = 0;
    uint64_t hits = 0;
    uint64_t misses = 0;
    uint64_t compulsory_misses = 0;
    uint64_t capacity_misses = 0;
    uint64_t conflict_misses = 0;

    //classificacao de misses
    list<uint64_t> fa_lru;
    unordered_set<uint64_t> fa_lru_set;

}