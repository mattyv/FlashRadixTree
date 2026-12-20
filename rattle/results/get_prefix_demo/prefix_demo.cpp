// What does MatchMode::Prefix `get` return for keys that were never inserted?
#include "FlashRadixTree.hpp"
#include <cstdio>
#include <string>
#include <vector>
template <MatchMode M> static void show(const char* mode, const std::vector<std::pair<std::string,int>>& keys, const std::vector<std::string>& probes) {
    FlashRadixTree<std::string, int, M> tree;
    std::printf("%s tree with {", mode);
    for (auto& kv : keys) { tree.insert(kv.first, int(kv.second)); std::printf(" \"%s\"->%d", kv.first.c_str(), kv.second); }
    std::printf(" }\n");
    for (auto& p : probes) {
        auto* n = tree.get(p);
        if (n) std::printf("  get(\"%s\") = %d\n", p.c_str(), n->value); else std::printf("  get(\"%s\") = not found\n", p.c_str());
    }
}
int main() {
    std::vector<std::pair<std::string,int>> one = {{"hello", 1}};
    std::vector<std::string> p1 = {"hello", "help", "h", "hxyzw", "hello world", "world"};
    show<MatchMode::Prefix>("Prefix", one, p1);
    show<MatchMode::Exact>("Exact ", one, p1);
    std::vector<std::pair<std::string,int>> two = {{"hello", 1}, {"help", 2}};
    std::vector<std::string> p2 = {"hello", "help", "hexp", "hxxlo", "hel", "helpful"};
    show<MatchMode::Prefix>("Prefix", two, p2);
    show<MatchMode::Exact>("Exact ", two, p2);
    return 0;
}
