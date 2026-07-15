#include <iostream>
#include <cstdint>
#include <cmath>
#include <vector>
#include <list>
#include <unordered_set>
#include <random>
#include <string>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <algorithm>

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

    unordered_set<uint64_t> seen_blocks;

    //classificacao de misses em cache totalmente associativa virtual
    list<uint64_t> fa_lru;
    unordered_set<uint64_t> fa_lru_set;

    mt19937 rng; //random

    CacheLevel(string name, uint32_t nsets, uint32_t bsize, uint32_t assoc) 
        : name(name), nsets(nsets), bsize(bsize), assoc(assoc) {
        capacity_bytes = nsets * bsize * assoc;
        num_blocks = nsets * assoc;

        index_shift = log2(bsize);
        index_mask = nsets - 1;
        tag_shift = index_shift + log2(nsets);

        sets.resize(nsets);

        rng.seed(6967); //seed aleatoria
    }

    bool access(uint64_t addr) {
        total_accesses++;

        uint64_t block_addr = addr / bsize; //calcula o endereco do bloco
        uint64_t index = (addr >> index_shift) & index_mask;
        uint64_t tag = addr >> tag_shift;

        auto& current_set = sets[index];
        auto it = find(current_set.begin(), current_set.end(), tag); //busca um bloco, se nao achar sinaliza um miss
        bool is_hit = (it != current_set.end());

        bool is_compulsory = false;
        //se o bloco NAO for encontrado no historico
        if (seen_blocks.find(block_addr) == seen_blocks.end()) {
            seen_blocks.insert(block_addr); //add no historico
            is_compulsory = true; //primeira vez que aparece o bloco
        }

        bool in_fa_lru = (fa_lru_set.find(block_addr) != fa_lru_set.end());
        if (in_fa_lru) {
            // Se hit no FA-LRU, move para o final (MRU - Most Recently Used)
            auto fa_it = find(fa_lru.begin(), fa_lru.end(), block_addr);
            if (fa_it != fa_lru.end()) {
                fa_lru.erase(fa_it);
            }

            fa_lru.push_back(block_addr);
        }else {
            //se miss no FA-LRU, insere e descarta o mais antigo
            if (fa_lru.size() >= num_blocks && num_blocks > 0) {
                uint64_t victim = fa_lru.front();
                fa_lru.pop_front();
                fa_lru_set.erase(victim);
            }
            if (num_blocks > 0) {
                fa_lru.push_back(block_addr);
                fa_lru_set.insert(block_addr);
            }
        }

        if (is_hit) {
            hits++;
        } else {
            misses++;
            if (is_compulsory) {
                compulsory_misses++;
            } else {
                //se nao e compulsorio
                if (in_fa_lru) {
                    //se o bloco esta na totalmente associativa, mas a cache real e limitada
                    conflict_misses++;
                } else {
                    //se nao esta na totalmente associativa, expulso por espaço fisico
                    capacity_misses++;
                }
            }

            // insercao na cache
            if (current_set.size() < assoc) {
                current_set.push_back(tag);
            } else if (assoc > 0) {
                //se miss escolhe um bloco aleatorio para substituir
                uniform_int_distribution<uint32_t> dist(0, assoc - 1);
                uint32_t victim_idx = dist(rng);
                current_set[victim_idx] = tag;
            }
        }
        return is_hit;
    }        
};

//confere se e potencia de 2
bool is_power_of_two(uint32_t n) {
    return n > 0 && (n & (n - 1)) == 0;
}

//arruma de big para little endian
uint32_t swap_endian(uint32_t val) {
    return ((val >> 24) & 0xff) |
           ((val << 8)  & 0xff0000) |
           ((val >> 8)  & 0xff00) |
           ((val << 24) & 0xff000000);
}

//confere as entradas por parametro
bool parse_config(const string& config, uint32_t& nsets, uint32_t& bsize, uint32_t& assoc) {
    stringstream ss(config);
    string s_nsets, s_bsize, s_assoc;
    if (getline(ss, s_nsets, ':') && getline(ss, s_bsize, ':') && getline(ss, s_assoc)) {
        try {
            nsets = stoul(s_nsets);
            bsize = stoul(s_bsize);
            assoc = stoul(s_assoc);
            return is_power_of_two(nsets) && is_power_of_two(bsize) && is_power_of_two(assoc);
        } catch (...) {
            return false;
        }
    }
    return false;
}

int main (int argc, char *argv[]) {
    uint32_t default_nsets = 2048;
    uint32_t default_bsize = 8;
    uint32_t default_assoc = 1;

    vector<CacheLevel> caches;
    string input_file = "cacheSimulatorInput1.bin";

    if (argc == 1) {
        // Caso 1: Nenhuma configuracao passada. Usa padrao de 1 nivel e o arquivo padrao.
        caches.push_back(CacheLevel("L1", default_nsets, default_bsize, default_assoc));
    } else {
        // Verifica se o ultimo argumento se parece com uma configuracao de cache (contem o caractere ':')
        string last_arg = argv[argc - 1];
        bool last_is_config = (last_arg.find(':') != string::npos);

        if (last_is_config) {
            // Caso 2: Todos os argumentos sao configuracoes de cache. O arquivo padrao sera usado.
            for (int i = 1; i < argc; ++i) {
                uint32_t nsets, bsize, assoc;
                if (!parse_config(argv[i], nsets, bsize, assoc)) {
                    cerr << "Erro: Configuracao de cache invalida ou nao e potencia de 2: " << argv[i] << "\n";
                    return 1;
                }
                string level_name = "L" + to_string(i);
                caches.push_back(CacheLevel(level_name, nsets, bsize, assoc));
            }
        } else {
            // Caso 3: O ultimo argumento eh o caminho de um arquivo binario customizado (sobrescreve o padrao).
            input_file = last_arg;
            if (argc == 2) {
                // Apenas "./cache_simulator outro_arquivo.bin" -> usa padrao L1
                caches.push_back(CacheLevel("L1", default_nsets, default_bsize, default_assoc));
            } else {
                // Configuracoes personalizadas + arquivo customizado no final
                for (int i = 1; i < argc - 1; ++i) {
                    uint32_t nsets, bsize, assoc;
                    if (!parse_config(argv[i], nsets, bsize, assoc)) {
                        cerr << "Erro: Configuracao de cache invalida ou nao e potencia de 2: " << argv[i] << "\n";
                        return 1;
                    }
                    string level_name = "L" + to_string(i);
                    caches.push_back(CacheLevel(level_name, nsets, bsize, assoc));
                }
            }
        }
    }
    ifstream infile(input_file, ios::binary);
    if (!infile) {
        cerr << "Erro: Nao foi possivel abrir o arquivo de entrada: " << input_file << "\\n";
        return 1;
    }

    uint32_t address;
    while (infile.read(reinterpret_cast<char*>(&address), sizeof(address))) {
        address = swap_endian(address);
        for (size_t i = 0; i < caches.size(); ++i) {
            bool hit = caches[i].access(address);
            if (hit) {
                break;
            }
        }
    }
    cout << "========================================================================\n";
    cout << "                    RELATORIO DE ESTATISTICAS DA CACHE                  \n";
    cout << "========================================================================\n";
    
    for (size_t i = 0; i < caches.size(); ++i) {
        const auto& c = caches[i];
        double hit_ratio = c.total_accesses > 0 ? (double)c.hits / c.total_accesses * 100.0 : 0.0;
        double miss_ratio = c.total_accesses > 0 ? (double)c.misses / c.total_accesses * 100.0 : 0.0;
        
        cout << "Nivel: " << c.name << "\n";
        cout << "  Configuracao:        Sets=" << c.nsets << ", BlockSize=" << c.bsize << "B, Assoc=" << c.assoc << "\n";
        cout << "  Acessos Totais:      " << c.total_accesses << "\n";
        cout << "  Hits:                " << c.hits << " (" << fixed << setprecision(2) << hit_ratio << "%)\n";
        cout << "  Misses:              " << c.misses << " (" << miss_ratio << "%)\n";
        cout << "  Classificacao de Misses:\n";
        cout << "    - Compulsorios:    " << c.compulsory_misses << "\n";
        cout << "    - Capacidade:      " << c.capacity_misses << "\n";
        cout << "    - Conflito:        " << c.conflict_misses << "\n";
        cout << "------------------------------------------------------------------------\n";
    }
    return 0;
}