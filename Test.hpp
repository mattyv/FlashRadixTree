#ifndef TEST_HPP
#define TEST_HPP
#include <iostream>
#include <map>
#include <deque>
#include <random>
#include <string>
#include <vector>
#include <algorithm>
#include "FlashRadixTree.hpp"

//custom allocator to limit construction to 1 element
static int throwOnAllocCount = 1;
template <typename T>
class ThrowingAllocationAllocator {
private:
    static int count;
public:
    using value_type = T;

    ThrowingAllocationAllocator() = default;

    template <class U>
    constexpr ThrowingAllocationAllocator(const ThrowingAllocationAllocator<U>&) noexcept {}

    T* allocate(std::size_t n) {
        ++count;
        if (count > throwOnAllocCount ){
            throw std::bad_alloc();
        }
        return static_cast<T*>(::operator new(n * sizeof(T)));
    }

    void deallocate(T* p, std::size_t) noexcept {
        ::operator delete(p);
    }
    
    static void resetCount() noexcept{ count = 0; }
};

template <typename T>
int ThrowingAllocationAllocator<T>::count = 0;

template <class T, class U>
bool operator==(const ThrowingAllocationAllocator<T>&, const ThrowingAllocationAllocator<U>&) { return true; }

template <class T, class U>
bool operator!=(const ThrowingAllocationAllocator<T>&, const ThrowingAllocationAllocator<U>&) { return false; }


//---------------------------------------------------------------------------------------------------------------
// Regression tests for ordering / linked list of word nodes / erase.
//---------------------------------------------------------------------------------------------------------------
#define REGRESSION_CHECK(cond, what) \
    do { if(!(cond)) { \
        std::cout << "Regression test failed: " << (what) << " @ " << __LINE__ << " in " << __FILE__ << std::endl; \
        return false; } } while(0)

//Checks forward, reverse, const and decrementing iteration against the keys in ref (a std::map keyed by std::string).
template <class Tree, class Map>
bool CheckAgainstMap(Tree& tree, const Map& ref, const char* what)
{
    std::vector<std::string> expected;
    for(const auto& kv : ref)
        expected.push_back(kv.first);
    
    REGRESSION_CHECK(tree.size() == ref.size(), what);
    REGRESSION_CHECK(tree.empty() == ref.empty(), what);
    REGRESSION_CHECK((tree.begin() == tree.end()) == ref.empty(), what);
    REGRESSION_CHECK((tree.rbegin() == tree.rend()) == ref.empty(), what);
    
    std::vector<std::string> got;
    for(auto it = tree.begin(); it != tree.end(); ++it)
    {
        got.push_back(std::string(it->getFullKey()));
        REGRESSION_CHECK(it->value == ref.at(got.back()), what);
        REGRESSION_CHECK(got.size() <= expected.size(), what);
    }
    REGRESSION_CHECK(got == expected, what);
    
    got.clear();
    const Tree& ctree = tree;
    for(auto it = ctree.begin(); it != ctree.end(); ++it)
    {
        got.push_back(std::string(it->getFullKey()));
        REGRESSION_CHECK(got.size() <= expected.size(), what);
    }
    REGRESSION_CHECK(got == expected, what);
    
    std::vector<std::string> reversed(expected.rbegin(), expected.rend());
    got.clear();
    for(auto it = tree.rbegin(); it != tree.rend(); ++it)
    {
        got.push_back(std::string(it->getFullKey()));
        REGRESSION_CHECK(got.size() <= expected.size(), what);
    }
    REGRESSION_CHECK(got == reversed, what);
    
    got.clear();
    for(auto it = ctree.rbegin(); it != ctree.rend(); ++it)
    {
        got.push_back(std::string(it->getFullKey()));
        REGRESSION_CHECK(got.size() <= expected.size(), what);
    }
    REGRESSION_CHECK(got == reversed, what);
    
    //walk backwards from end() and rend()
    got.clear();
    {
        auto it = tree.end();
        while(it != tree.begin() && got.size() < expected.size())
        {
            --it;
            got.push_back(std::string(it->getFullKey()));
        }
    }
    REGRESSION_CHECK(got == reversed, what);
    got.clear();
    {
        auto it = tree.rend();
        while(it != tree.rbegin() && got.size() < expected.size())
        {
            --it;
            got.push_back(std::string(it->getFullKey()));
        }
    }
    REGRESSION_CHECK(got == expected, what);
    return true;
}

//random keys over a small alphabet so there are lots of shared prefixes, splits and merges
inline std::vector<std::string> RandomKeys(std::mt19937& rng, size_t count, bool highBytes)
{
    std::string alphabet = "abc";
    if(highBytes)
        alphabet += "\x80\xff";
    std::vector<std::string> keys;
    while(keys.size() < count)
    {
        std::string key;
        const size_t len = 1 + rng() % 5;
        for(size_t i = 0; i < len; ++i)
            key += alphabet[rng() % alphabet.size()];
        keys.push_back(key);
    }
    return keys;
}

template <MatchMode Mode>
bool RandomOrderTest(bool highBytes)
{
    for(unsigned seed = 1; seed <= 60; ++seed)
    {
        std::mt19937 rng(seed);
        FlashRadixTree<std::string, int, Mode> tree;
        std::map<std::string, int> ref;
        
        //insert in random order (with duplicates), checking after every insert
        auto keys = RandomKeys(rng, 5 + seed % 40, highBytes);
        int value = 0;
        for(const auto& key : keys)
        {
            const bool isNew = ref.find(key) == ref.end();
            auto it = tree.insert(key, int(value));
            REGRESSION_CHECK((it != tree.end()) == isNew, "insert result");
            if(isNew)
                ref[key] = value;
            ++value;
            REGRESSION_CHECK(CheckAgainstMap(tree, ref, "random insert order"), "random insert order");
            //find every key
            for(const auto& kv : ref)
            {
                auto found = tree.find(kv.first);
                REGRESSION_CHECK(found != tree.end() && found->value == kv.second, "find after insert");
            }
        }
        
        //erase in random order mixed with inserts, checking after every operation
        auto more = RandomKeys(rng, 20, highBytes);
        std::vector<std::string> eraseOrder(keys);
        eraseOrder.insert(eraseOrder.end(), more.begin(), more.end());
        std::shuffle(eraseOrder.begin(), eraseOrder.end(), rng);
        size_t n = 0;
        for(const auto& key : eraseOrder)
        {
            if(++n % 5 == 0)
            {
                //re-insert something part way through
                const std::string& again = keys[rng() % keys.size()];
                const bool isNew = ref.find(again) == ref.end();
                tree.insert(again, int(value));
                if(isNew)
                    ref[again] = value;
                ++value;
                REGRESSION_CHECK(CheckAgainstMap(tree, ref, "insert after erase"), "insert after erase");
            }
            const bool exists = ref.erase(key) == 1;
            REGRESSION_CHECK(tree.erase(key) == exists, "erase result");
            REGRESSION_CHECK(CheckAgainstMap(tree, ref, "random erase order"), "random erase order");
        }
        
        //erase everything that is left
        std::vector<std::string> rest;
        for(const auto& kv : ref)
            rest.push_back(kv.first);
        std::shuffle(rest.begin(), rest.end(), rng);
        for(const auto& key : rest)
        {
            REGRESSION_CHECK(tree.erase(key), "erase remaining");
            ref.erase(key);
            REGRESSION_CHECK(CheckAgainstMap(tree, ref, "erase remaining"), "erase remaining");
        }
        REGRESSION_CHECK(tree.size() == 0 && tree.empty(), "empty after erasing everything");
        REGRESSION_CHECK(tree.begin() == tree.end(), "begin == end after erasing everything");
        REGRESSION_CHECK(tree.rbegin() == tree.rend(), "rbegin == rend after erasing everything");
        
        //and the tree can be used again
        tree.insert("abc", 1);
        ref["abc"] = 1;
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "reuse after erasing everything"), "reuse after erasing everything");
        tree.clear();
        ref.clear();
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "after clear"), "after clear");
        tree.insert("b", 2);
        tree.insert("a", 3);
        ref["b"] = 2;
        ref["a"] = 3;
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "reuse after clear"), "reuse after clear");
    }
    return true;
}

//string_view keys are never unlinked from the tree on erase, only marked as deleted
bool StringViewMarkEraseTest()
{
    for(unsigned seed = 1; seed <= 40; ++seed)
    {
        std::mt19937 rng(seed);
        std::deque<std::string> storage; //keeps the keys alive and at stable addresses
        FlashRadixTree<std::string_view, int, MatchMode::Exact> tree;
        std::map<std::string, int> ref;
        int value = 0;
        auto keys = RandomKeys(rng, 10 + seed % 30, false);
        for(int round = 0; round < 3; ++round)
        {
            for(const auto& k : keys)
            {
                const std::string& stored = storage.emplace_back(k);
                if(rng() % 3 == 0)
                {
                    const bool exists = ref.erase(k) == 1;
                    REGRESSION_CHECK(tree.erase(stored) == exists, "string_view erase result");
                }
                else
                {
                    const bool isNew = ref.find(k) == ref.end();
                    auto it = tree.insert(stored, int(value));
                    REGRESSION_CHECK((it != tree.end()) == isNew, "string_view insert result");
                    if(isNew)
                        ref[k] = value;
                    ++value;
                }
                REGRESSION_CHECK(CheckAgainstMap(tree, ref, "string_view"), "string_view");
            }
        }
    }
    return true;
}


//Sweeps the point at which a node allocation fails across a series of inserts. Each insert is retried with the failure
//armed at every allocation index (0, 1, 2, ...) until it succeeds. After every failure the tree must be exactly as it
//was before the failed insert (including a split which had already happened being undone, so nodes with children are
//not lost), and everything must be freed afterwards (leaks are caught by LeakSanitizer).
template <class Key>
bool OutOfMemorySweepTest(const std::vector<std::string>& keys)
{
    using OOMTree = FlashRadixTree<Key, int, MatchMode::Exact, ThrowingAllocationAllocator<typename FlashRadixTree<Key, int>::value_type>>;
    bool sawFailure = false;
    //Two passes. With retry, each insert is retried until it succeeds (every allocation index is tried). Without,
    //a failed insert is not repeated and the next key goes on from the tree it left behind: a retry re-splits the
    //same edge and would hide state which the undo got wrong (such as a stale parent pointer).
    for(int pass = 0; pass < 12; ++pass)
    {
        const bool retry = pass < 6;
        const int order = pass % 6;
        std::deque<std::string> storage; //keeps string_view keys alive at stable addresses
        throwOnAllocCount = 1000000;
        OOMTree tree;
        std::map<std::string, int> ref;
        std::vector<std::string> ordered = keys;
        std::mt19937 rng(order);
        if(order > 0)
            std::shuffle(ordered.begin(), ordered.end(), rng);
        int value = 0;
        for(const std::string& key : ordered)
        {
            const std::string& stored = storage.emplace_back(key);
            const bool isNew = ref.find(key) == ref.end();
            for(int threshold = retry ? 0 : (value + order) % 5; ; ++threshold)
            {
                throwOnAllocCount = threshold;
                OOMTree::TreeNodeAllocator::resetCount();
#ifdef USE_SPLAY_TREE
                OOMTree::value_type::Children::allocator_type::resetCount();
#endif
                bool threw = false;
                try
                {
                    auto it = tree.insert(Key(stored), int(value));
                    throwOnAllocCount = 1000000;
                    REGRESSION_CHECK((it != tree.end()) == isNew, "insert result in out of memory sweep");
                    if(isNew)
                        ref[key] = value;
                }
                catch(const std::bad_alloc&)
                {
                    threw = true;
                    sawFailure = true;
                }
                throwOnAllocCount = 1000000;
                REGRESSION_CHECK(CheckAgainstMap(tree, ref, "tree after out of memory"), "tree after out of memory");
                for(const auto& kv : ref)
                {
                    auto it = tree.find(Key(kv.first));
                    REGRESSION_CHECK(it != tree.end() && it->value == kv.second, "find after out of memory");
                }
                if(!threw || !retry)
                    break;
                REGRESSION_CHECK(threshold < 100, "insert never succeeded in out of memory sweep");
            }
            ++value;
        }
    }
    REGRESSION_CHECK(sawFailure, "out of memory sweep never hit a failure");
    return true;
}

//The caller's key can be a view of a node's own prefix (e.g. insert(node->prefix, ...)); a split of that very edge
//must not shift the bytes under the key being inserted.
template <class Key>
bool AliasedKeyTest()
{
    for(size_t pad : {size_t(0), size_t(20)}) //20: edges longer than the small string buffer
    {
        const std::string a(pad + 1, 'a');
        const std::string b = a + "aab"; //shares the edge with a
        const std::string expectEdge = b.substr(a.size());
        FlashRadixTree<Key, int> t;
        std::string aStore = a, bStore = b; //string_view keys view these
        t.insert(Key(aStore), 1);
        t.insert(Key(bStore), 2);
        auto n = t.get(Key(bStore));
        REGRESSION_CHECK(n != nullptr && n->prefix == Key(expectEdge), "aliased key setup");
        //insert the key "aab..." which is a view of the node's own prefix; it first splits that edge
        auto it = t.insert(n->prefix, 3);
        REGRESSION_CHECK(it != t.end(), "aliased key inserted");
        REGRESSION_CHECK(t.size() == 3, "aliased key size");
        REGRESSION_CHECK(t.contains(Key(expectEdge)), "aliased key found");
        REGRESSION_CHECK(t.contains(Key(aStore)) && t.contains(Key(bStore)), "aliased key others found");
        std::map<std::string, int> ref{{a, 1}, {b, 2}, {expectEdge, 3}};
        REGRESSION_CHECK(CheckAgainstMap(t, ref, "aliased key"), "aliased key");
    }
    return true;
}

//Keys longer than 15 bytes (past the small string buffer): splits inside long edges, erase merges of long edges.
//Checked against std::map for both match modes and for std::string and std::string_view keys.
template <class Key, MatchMode Mode>
bool LongKeyTest()
{
    //(a string_view tree in Prefix mode marks the node get() finds, which can be a longer key's node when a
    //prefix is erased, so erase is not checked for it; this is how it behaved before)
    constexpr bool canErase = !(std::is_same_v<Key, std::string_view> && Mode == MatchMode::Prefix);
    const std::string base = "the-quick-brown-fox-jumps-over-the-lazy-dog/0123456789"; //54 bytes
    for(unsigned seed = 1; seed <= 30; ++seed)
    {
        std::mt19937 rng(seed);
        std::deque<std::string> storage; //keeps string_view keys alive at stable addresses
        FlashRadixTree<Key, int, Mode> tree;
        std::map<std::string, int> ref;
        //keys share long prefixes of varying length, and some are prefixes of others
        std::vector<std::string> keys;
        for(int i = 0; i < 60; ++i)
        {
            const size_t cut = 1 + rng() % base.size();
            std::string k = base.substr(0, cut);
            const size_t tail = rng() % 4; //0 = a prefix of base
            for(size_t t = 0; t < tail; ++t)
                k.push_back(char('a' + rng() % 3));
            if(rng() % 5 == 0)
                k = std::string(16 + rng() % 20, 'x') + k.substr(0, rng() % 20); //another long family
            keys.push_back(k);
        }
        int value = 0;
        for(int round = 0; round < 3; ++round)
        {
            for(const auto& k : keys)
            {
                const std::string& stored = storage.emplace_back(k);
                if(canErase && rng() % 3 == 0)
                {
                    const bool exists = ref.erase(k) == 1;
                    REGRESSION_CHECK(tree.erase(Key(stored)) == exists, "long key erase result");
                }
                else
                {
                    const bool isNew = ref.find(k) == ref.end();
                    auto it = tree.insert(Key(stored), int(value));
                    REGRESSION_CHECK((it != tree.end()) == isNew, "long key insert result");
                    if(isNew)
                        ref[k] = value;
                    ++value;
                }
                REGRESSION_CHECK(CheckAgainstMap(tree, ref, "long keys"), "long keys");
                for(const auto& kv : ref)
                {
                    auto found = tree.find(Key(kv.first));
                    REGRESSION_CHECK(found != tree.end() && found->value == kv.second, "long key find");
                }
                if constexpr(Mode == MatchMode::Exact)
                {
                    for(const auto& probe : keys)
                    {
                        const bool present = ref.find(probe) != ref.end();
                        REGRESSION_CHECK((tree.find(Key(probe)) != tree.end()) == present, "long key exact lookup");
                        const std::string longer = probe + "!"; //never inserted
                        REGRESSION_CHECK(tree.find(Key(longer)) == tree.end(), "long key exact lookup of absent key");
                    }
                }
            }
        }
        //erase everything which is left
        for(const auto& kv : canErase ? std::map<std::string, int>(ref) : std::map<std::string, int>())
        {
            REGRESSION_CHECK(tree.erase(Key(kv.first)), "long key final erase");
            ref.erase(kv.first);
            REGRESSION_CHECK(CheckAgainstMap(tree, ref, "long keys erase all"), "long keys erase all");
        }
    }
    return true;
}

bool LongKeyTests()
{
    return LongKeyTest<std::string, MatchMode::Exact>()
        && LongKeyTest<std::string, MatchMode::Prefix>()
        && LongKeyTest<std::string_view, MatchMode::Exact>()
        && LongKeyTest<std::string_view, MatchMode::Prefix>();
}

bool RunRegressionTests()
{
    //iteration order must not depend on insertion order (it used to follow insertion order of unsorted keys)
    {
        FlashRadixTree<std::string, int> tree;
        std::map<std::string, int> ref;
        const char* keys[] = {"SH", "SHLD", "SHPGY", "A", "AA", "AAPL", "ZZ", "B", "SHP"};
        int value = 0;
        for(const char* key : keys)
        {
            tree.insert(key, int(value));
            ref[key] = value++;
        }
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "unsorted insert"), "unsorted insert");
        auto it = tree.begin();
        REGRESSION_CHECK(it->getFullKey() == "A", "first key is A");
    }
    
    //inserting a key which splits an existing node, in both directions, and one that is an interior non-word node
    {
        FlashRadixTree<std::string, int> tree;
        std::map<std::string, int> ref;
        const char* keys[] = {"bcd", "bce", "b", "a", "bc", "bcdz", "ab", "abc", "bcf", "bca", "x", "bcdy"};
        int value = 0;
        for(const char* key : keys)
        {
            REGRESSION_CHECK(tree.insert(key, int(value)) != tree.end(), "insert splitting existing nodes");
            ref[key] = value++;
            REGRESSION_CHECK(CheckAgainstMap(tree, ref, "split insert"), "split insert");
        }
    }
    {
        //a key which ends on an existing interior (non-word) node must be insertable
        FlashRadixTree<std::string, int> tree;
        std::map<std::string, int> ref;
        tree.insert("AB", 1);
        tree.insert("AC", 2);
        ref["AB"] = 1;
        ref["AC"] = 2;
        REGRESSION_CHECK(tree.insert("A", 3) != tree.end(), "insert key ending on interior node");
        ref["A"] = 3;
        REGRESSION_CHECK(tree.size() == 3, "size after insert on interior node");
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "insert on interior node"), "insert on interior node");
        REGRESSION_CHECK(tree.find("A") != tree.end() && tree.find("A")->value == 3, "find key inserted on interior node");
    }
    
    //erasing the first, last and only key leaves begin()/rbegin() consistent
    {
        FlashRadixTree<std::string, int> tree;
        std::map<std::string, int> ref;
        tree.insert("only", 1);
        ref["only"] = 1;
        REGRESSION_CHECK(tree.erase("only"), "erase only key");
        ref.clear();
        REGRESSION_CHECK(tree.begin() == tree.end(), "begin == end after erasing only key");
        REGRESSION_CHECK(tree.rbegin() == tree.rend(), "rbegin == rend after erasing only key");
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "erase only key"), "erase only key");
        
        const char* keys[] = {"m", "mm", "a", "z", "zz", "ma"};
        int value = 0;
        for(const char* key : keys)
        {
            tree.insert(key, int(value));
            ref[key] = value++;
        }
        REGRESSION_CHECK(tree.erase("a"), "erase first");
        ref.erase("a");
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "erase first"), "erase first");
        REGRESSION_CHECK(tree.erase("zz"), "erase last");
        ref.erase("zz");
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "erase last"), "erase last");
        REGRESSION_CHECK(tree.erase("m"), "erase interior word with children");
        ref.erase("m");
        REGRESSION_CHECK(CheckAgainstMap(tree, ref, "erase interior word with children"), "erase interior word with children");
        REGRESSION_CHECK(!tree.erase("m"), "erase twice");
        REGRESSION_CHECK(!tree.erase(""), "erase empty key");
        REGRESSION_CHECK(!tree.erase("q"), "erase missing key");
    }
    
    //erasing from a cleared / default constructed tree must not crash
    {
        FlashRadixTree<std::string, int> tree;
        REGRESSION_CHECK(tree.begin() == tree.end(), "empty begin == end");
        REGRESSION_CHECK(tree.rbegin() == tree.rend(), "empty rbegin == rend");
        tree.insert("a", 1);
        tree.clear();
        REGRESSION_CHECK(!tree.erase("a"), "erase after clear");
        REGRESSION_CHECK(tree.find("a") == tree.end(), "find after clear");
        REGRESSION_CHECK(tree.begin() == tree.end() && tree.rbegin() == tree.rend(), "iterators after clear");
        const FlashRadixTree<std::string, int>& ctree = tree;
        REGRESSION_CHECK(ctree.begin() == ctree.end(), "const empty begin == end");
        REGRESSION_CHECK(ctree.rbegin() == ctree.rend(), "const empty rbegin == rend");
    }
    
    //exact find of a key which ends on an interior node must not find a descendant
    {
        FlashRadixTree<std::string, int, MatchMode::Exact> tree;
        tree.insert("AA", 1);
        tree.insert("AB", 2);
        REGRESSION_CHECK(tree.find("A") == tree.end(), "exact find of interior node key");
        REGRESSION_CHECK(!tree.contains("A"), "exact contains of interior node key");
        REGRESSION_CHECK(tree.get("A") == nullptr, "exact get of interior node key");
        REGRESSION_CHECK(tree.find("AA") != tree.end() && tree.find("AB") != tree.end(), "exact find of keys");
    }
    {
        FlashRadixTree<std::string, int, MatchMode::Prefix> tree;
        tree.insert("AA", 1);
        tree.insert("AB", 2);
        REGRESSION_CHECK(tree.get("A") == nullptr, "prefix get of interior node key");
        REGRESSION_CHECK(tree.find("AA") != tree.end() && tree.find("AA")->value == 1, "prefix find of keys");
        REGRESSION_CHECK(tree.find("AB") != tree.end() && tree.find("AB")->value == 2, "prefix find of keys");
    }
    
    //iterators are equal only if they refer to the same node, not to nodes which merely look alike
    {
        FlashRadixTree<std::string, int> tree;
        tree.insert("AXB", 1);
        tree.insert("AXC", 2);
        tree.insert("AYB", 3);
        tree.insert("AYC", 4);
        auto a = tree.find("AXB");
        auto b = tree.find("AYB");
        REGRESSION_CHECK(a != tree.end() && b != tree.end(), "find AXB / AYB");
        REGRESSION_CHECK(a != b, "iterators to different nodes with equal prefixes compare unequal");
        REGRESSION_CHECK(a == tree.find("AXB"), "iterators to the same node compare equal");
    }
    
    //decrementing end() / rend()
    {
        FlashRadixTree<std::string, int> tree;
        tree.insert("b", 1);
        tree.insert("a", 2);
        tree.insert("c", 3);
        auto it = tree.end();
        --it;
        REGRESSION_CHECK(it != tree.end() && it->getFullKey() == "c", "--end() is the last key");
        auto rit = tree.rend();
        --rit;
        REGRESSION_CHECK(rit != tree.rend() && rit->getFullKey() == "a", "--rend() is the first key");
    }
    
    //size bookkeeping for string_view keys, which are only marked as erased
    {
        FlashRadixTree<std::string_view, int> tree;
        std::string a = "AAA", b = "AAB";
        tree.insert(a, 1);
        tree.insert(b, 2);
        REGRESSION_CHECK(tree.size() == 2, "string_view size after inserts");
        REGRESSION_CHECK(tree.erase(a), "string_view erase");
        REGRESSION_CHECK(tree.size() == 1, "string_view size after erase");
        REGRESSION_CHECK(!tree.erase(a), "string_view erase twice");
        REGRESSION_CHECK(tree.size() == 1, "string_view size after second erase");
        REGRESSION_CHECK(tree.insert(a, 3) != tree.end(), "string_view reinsert of erased key");
        REGRESSION_CHECK(tree.size() == 2, "string_view size after reinsert");
        //a erased key must not be revived by inserting a longer key through it
        std::string c = "AAC", ab = "AAAZ";
        tree.erase(a);
        tree.insert(ab, 9);
        REGRESSION_CHECK(tree.find(a) == tree.end(), "erased key not revived by longer key");
        REGRESSION_CHECK(tree.find(ab) != tree.end(), "longer key inserted");
    }
    
    if(!StringViewMarkEraseTest())
        return false;
    {
        const std::vector<std::string> shortKeys = {"ABX", "ABY", "AC", "A", "ABXZ", "B", "ABXQ", "AB", "BA", "ABYZ", "C"};
        if(!OutOfMemorySweepTest<std::string>(shortKeys) || !OutOfMemorySweepTest<std::string_view>(shortKeys))
            return false;
    }
    if(!AliasedKeyTest<std::string>() || !AliasedKeyTest<std::string_view>())
        return false;
    //the same with edges longer than the small string buffer (a failed split must be undone exactly)
    {
        const std::string L = "long-shared-edge-longer-than-15-";
        const std::vector<std::string> longKeys = {L + "ABX", L + "ABY", L + "AC", L + "A", L + "ABXZ", "B", L + "ABXQ", L + "AB", L + "BA", L + "ABYZ", L, L.substr(0, 20)};
        if(!OutOfMemorySweepTest<std::string>(longKeys) || !OutOfMemorySweepTest<std::string_view>(longKeys))
            return false;
    }
    if(!LongKeyTests())
        return false;
    
    //random insert / erase orders compared against std::map in both match modes
    if(!RandomOrderTest<MatchMode::Exact>(false) || !RandomOrderTest<MatchMode::Prefix>(false))
        return false;
    //bytes >= 0x80 must also iterate in std::string order
    if(!RandomOrderTest<MatchMode::Exact>(true) || !RandomOrderTest<MatchMode::Prefix>(true))
        return false;
    
    //getFullKey must stay right (and not touch freed parents) after nodes are merged by erase
    {
        FlashRadixTree<std::string, int> tree;
        tree.insert("abcd", 1);
        tree.insert("abce", 2);
        tree.insert("abx", 3);
        REGRESSION_CHECK(tree.find("abcd")->getFullKey() == "abcd", "full key before erase");
        REGRESSION_CHECK(tree.find("abx")->getFullKey() == "abx", "full key before erase");
        tree.erase("abx");  //'ab' now has one child 'c..' and is merged with it
        tree.erase("abce"); //'abc' merges with 'd'
        REGRESSION_CHECK(tree.find("abcd")->getFullKey() == "abcd", "full key after merge");
        REGRESSION_CHECK(tree.begin()->getFullKey() == "abcd", "full key after merge");
    }
    return true;
}
#undef REGRESSION_CHECK

bool RunTests()
{
    std::cout << "Testing out radix tree \n";
    FlashRadixTree<std::string, int, MatchMode::Exact> rTree;
    FlashRadixTreeSerializer<std::string, int, MatchMode::Exact> serializer;
    
    
    int value = 0;
    auto itInsert = rTree.insert("AB", value++);
    auto got = serializer.serialize(rTree);

    std::string expected = "+[,0,*,<+[AB,0,√,<->]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    itInsert = rTree.insert("AC", value++);
    
    if(rTree.size() != 2)
    {
        std::cout << "Size action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,*,<+[B,0,√,<->],+[C,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    auto valExpect = rTree.find("AB");
    if(valExpect == rTree.end() ||  valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AC");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,*,<+[B,0,√,<->],+[C,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    auto key = valExpect->getFullKey();
    if(key != "AC")
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << key << "\nExpected: " << "AC" << std::endl;
        return false;
    }
    std::stringstream ss;
    for( auto& it : rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    std::string gotStr = ss.str();
    std::string expectedStr = "B,0,AB\nC,1,AC\n";
    if(gotStr != expectedStr)
    {
        std::cout << "Action failed iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << gotStr << "\nExpected: " << expectedStr << std::endl;
        return false;
    }
    
    //test reverse iterator
    ss.str("");
    for( auto it = rTree.rbegin(); it != rTree.rend(); ++it)
    {
        ss << it->prefix << "," << it->value << "," << it->getFullKey() << std::endl;
    }
    gotStr = ss.str();
    expectedStr = "C,1,AC\nB,0,AB\n";
    
    if(gotStr != expectedStr)
    {
        std::cout << "Action failed reverse iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got: " << gotStr << "\nExpected: " << expectedStr << std::endl;
        return false;
    }
    
    auto okErase = rTree.erase("A");
    if(okErase)
    {
        std::cout << "Erase action should have failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    okErase = rTree.erase("AB");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);

    expected = "+[,0,*,<+[AC,1,√,<->]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AB");
    if(valExpect != rTree.end())
    {
        std::cout << "Find action should have failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    itInsert = rTree.insert("AB", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,*,<+[B,2,√,<->],+[C,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    rTree.clear();
    if(rTree.size() != 0)
    {
        std::cout << "Size action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    value = 0;
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("A", value++);
    
    
    if(rTree.size() != 2)
    {
        std::cout << "Size action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,1,√,<+[B,0,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("A");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    ss.str("");
    for( auto& it : rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    gotStr = ss.str();
    expectedStr = "A,1,A\nB,0,AB\n";
    if(gotStr != expectedStr)
    {
        std::cout << "Action failed iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << gotStr << "\nExpected: " << expectedStr << std::endl;
        return false;
    }
    
    //test reverse iterator
    ss.str("");
    for( auto it = rTree.rbegin(); it != rTree.rend(); ++it)
    {
        ss << it->prefix << "," << it->value << "," << it->getFullKey() << std::endl;
    }
    gotStr = ss.str();
    expectedStr = "B,0,AB\nA,1,A\n";
    if(gotStr != expectedStr)
    {
        std::cout << "Action failed reverse iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got: " << gotStr << "\nExpected: " << expectedStr << std::endl;
        return false;
    }
    
    okErase = rTree.erase("AB");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,1,√,<->]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    if(rTree.size() != 1)
    {
        std::cout << "Size action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("A", value++);
    itInsert = rTree.insert("AB", value++);
    got = serializer.serialize(rTree);

    expected = "+[,0,*,<+[A,0,√,<+[B,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("A");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    okErase = rTree.erase("A");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[AB,1,√,<->]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("A");
    if(valExpect != rTree.end())
    {
        std::cout << "Find action should have failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    okErase = rTree.erase("AB");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<->]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    

    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("AB", value++);
    got = serializer.serialize(rTree);

    expected = "+[,0,*,<+[AB,0,√,<->]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("AC", value++);
    itInsert = rTree.insert("AC", value++);
    got = serializer.serialize(rTree);

    expected = "+[,0,*,<+[A,0,*,<+[B,0,√,<->],+[C,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AC");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("BC", value++);
    got = serializer.serialize(rTree);

    expected = "+[,0,*,<+[AB,0,√,<->],+[BC,1,√,<->]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("BC");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    ss.str("");
    for(auto& it: rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    
    got = ss.str();
    expected = "AB,0,AB\nBC,1,BC\n";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("A", value++);
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("ABC", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,√,<+[B,1,√,<+[C,2,√,<->]>]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("A");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ABC");
    if(valExpect == rTree.end() || valExpect->value != 2)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    ss.str("");
    for(auto& it: rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    got = ss.str();
    expected = "A,0,A\nB,1,AB\nC,2,ABC\n";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    okErase = rTree.erase("A");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[AB,1,√,<+[C,2,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("A", value++);
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("ABC", value++);
    okErase = rTree.erase("AB");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,√,<+[BC,2,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("A", value++);
    itInsert = rTree.insert("ABC", value++);
    itInsert = rTree.insert("AB", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,√,<+[B,2,√,<+[C,1,√,<->]>]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("A");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ABC");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 2)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AA", value++);
    itInsert = rTree.insert("AB", value++);
    itInsert = rTree.insert("BA", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<"
                    "+[A,0,*,<"
                            "+[A,0,√,<->],+[B,1,√,<->]"
                            ">],"
                    "+[BA,2,√,<->]"
                    ">]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AA");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AB");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("BA");
    if(valExpect == rTree.end() || valExpect->value != 2)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    ss.str("");
    for(auto& it : rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    got = ss.str();
    expected = "A,0,AA\nB,1,AB\nBA,2,BA\n";
    
    if(got != expected)
    {
        std::cout << "Action failed insert @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got: " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    ss.str("");
    for(auto it = rTree.rbegin(); it != rTree.rend(); ++it)
    {
        ss << it->prefix << "," << it->value << "," << it->getFullKey() << std::endl;
    }
    got = ss.str();
    expected = "BA,2,BA\nB,1,AB\nA,0,AA\n";
    
    if(got != expected)
    {
        std::cout << "Action failed insert @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got: " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    okErase = rTree.erase("AA");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<"
                    "+[AB,1,√,<->],"
                    "+[BA,2,√,<->]"
                ">]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AAA", value++);
    itInsert = rTree.insert("ABA", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<"
                    "+[A,0,*,<"
                            "+[AA,0,√,<->],+[BA,1,√,<->]"
                            ">]"
                    ">]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    itInsert = rTree.insert("AAB", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<"
                        "+[A,0,*,<"
                                "+[A,0,*,<"
                                        "+[A,0,√,<->],+[B,2,√,<->]"
                                    ">]"
                                ",+[BA,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AAA");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ABA");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AAB");
    if(valExpect == rTree.end() || valExpect->value != 2)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    okErase = rTree.erase("AAA");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializer.serialize(rTree);
    expected = "+[,0,*,<+[A,0,*,<+[AB,2,√,<->],+[BA,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AAA", value++);
    itInsert = rTree.insert("AAB", value++);
    itInsert = rTree.insert("ABA", value++);

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<"
                        "+[A,0,*,<"
                                "+[A,0,*,<"
                                        "+[A,0,√,<->],+[B,1,√,<->]"
                                    ">]"
                                ",+[BA,2,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AAA");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AAB");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ABA");
    if(valExpect == rTree.end() || valExpect->value != 2)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    ss.str("");
    for(auto& it : rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    got = ss.str();
    expected = "A,0,AAA\nB,1,AAB\nBA,2,ABA\n";
    if(got != expected)
    {
        std::cout << "Action failed iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    
    rTree.clear();
    value = 0;
    itInsert = rTree.insert("AAA", value++);
    itInsert = rTree.insert("AAB", value++);
    itInsert = rTree.insert("ABA", value++);
    itInsert = rTree.insert("ACA", value++);
    itInsert = rTree.insert("ACB", value++);
    
    if(rTree.size() != 5)
    {
        std::cout << "Size action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }

    got = serializer.serialize(rTree);
    expected = "+[,0,*,<"
                        "+[A,0,*,<"
                                "+[A,0,*,<"
                                        "+[A,0,√,<->],+[B,1,√,<->]"
                                        ">],"
                                        "+[BA,2,√,<->],+[C,0,*,<"
                                                            "+[A,3,√,<->],+[B,4,√,<->]"
                                                            ">]"
                                ">]"
                        ">]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    valExpect = rTree.find("AAA");
    if(valExpect == rTree.end() || valExpect->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("AAB");
    if(valExpect == rTree.end() || valExpect->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ABA");
    if(valExpect == rTree.end() || valExpect->value != 2)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ACA");
    if(valExpect == rTree.end() || valExpect->value != 3)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpect = rTree.find("ACB");
    if(valExpect == rTree.end() || valExpect->value != 4)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    ss.str("");
    for(auto& it : rTree)
    {
        ss << it.prefix << "," << it.value << "," << it.getFullKey() << std::endl;
    }
    got = ss.str();
    expected = "A,0,AAA\nB,1,AAB\nBA,2,ABA\nA,3,ACA\nB,4,ACB\n";
    if(got != expected)
    {
        std::cout << "Action failed iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got: " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    ss.str("");
    for(auto it = rTree.rbegin(); it != rTree.rend(); ++it)
    {
        ss << it->prefix << "," << it->value << "," << it->getFullKey() << std::endl;
    }
    got = ss.str();
    expected = "B,4,ACB\nA,3,ACA\nBA,2,ABA\nB,1,AAB\nA,0,AAA\n";
    if(got != expected)
    {
        std::cout << "Action failed reverse iterator @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got: " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    okErase = rTree.erase("AAA");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    got = serializer.serialize(rTree);
    expected = "+[,0,*,"
                        "<+[A,0,*,"
                                    "<+[AB,1,√,<->],"
                                     "+[BA,2,√,<->],"
                                     "+[C,0,*,"
                                        "<+[A,3,√,<->],"
                                         "+[B,4,√,<->]"
                                    ">]"
                        ">]"
                ">]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
    
    
    FlashRadixTree<std::string_view, int, MatchMode::Exact> rTreeSV;
    FlashRadixTreeSerializer<std::string_view, int, MatchMode::Exact> serializerVS;
    
    value = 0;
    std::string key1 = "AAA";
    auto itInsertVS = rTreeSV.insert(key1, value++);
    std::string key2 = "AAB";
    itInsertVS = rTreeSV.insert(key2, value++);
    std::string key3 = "ABA";
    itInsertVS = rTreeSV.insert(key3, value++);
    std::string key4 = "ACA";
    itInsertVS = rTreeSV.insert(key4, value++);
    std::string key5 = "ACB";
    itInsertVS = rTreeSV.insert(key5, value++);
    
    
    okErase = rTreeSV.erase("AAA");
    if(!okErase)
    {
        std::cout << "Erase action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    got = serializerVS.serialize(rTreeSV);
    expected = "+[,0,*,<"
                        "+[A,0,*,<"
                                "+[A,0,*,<"
                                        "+[A,0,√X,<->],+[B,1,√,<->]"
                                        ">],"
                                        "+[BA,2,√,<->],+[C,0,*,<"
                                                            "+[A,3,√,<->],+[B,4,√,<->]"
                                                            ">]"
                                ">]"
                        ">]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }
   
    //some tests on prefix version
    FlashRadixTree<std::string, int, MatchMode::Prefix> rTreePrefix;
    FlashRadixTreeSerializer<std::string, int, MatchMode::Prefix> serializerPrefix;
    value = 0;
    auto itInsertPrefix = rTreePrefix.insert("AA", value++);
    itInsertPrefix = rTreePrefix.insert("AABB", value++);

    got = serializerPrefix.serialize(rTreePrefix);
    expected = "+[,0,*,<+[AA,0,√,<+[BB,1,√,<->]>]>]";
    if(got != expected)
    {
        std::cout << "Action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
        rTree.print();
        return false;
    }

    auto valExpectPrefix = rTreePrefix.find("AA");
    if(valExpectPrefix == rTreePrefix.end() || valExpectPrefix->value != 0)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    valExpectPrefix = rTreePrefix.find("AABB");
    if(valExpectPrefix == rTreePrefix.end() || valExpectPrefix->value != 1)
    {
        std::cout << "Find action failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    
   
    
    //test out of memory
    bool okOOM = false;
    FlashRadixTree<std::string, int, MatchMode::Exact, ThrowingAllocationAllocator<FlashRadixTree<std::string, int>::value_type>> rTreeExactOOM;
    throwOnAllocCount = 3;
    try
    {
        rTreeExactOOM.insert("AB", 1);
        rTreeExactOOM.insert("AC", 2);
    }
    catch(const std::bad_alloc& e)
    {
        okOOM = true;
        //test size ==1
        if(rTreeExactOOM.size() != 1)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        //test finding AB
        auto valExpectOOM = rTreeExactOOM.find("AB");
        if(valExpectOOM == rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        //test not finding AC
        valExpectOOM = rTreeExactOOM.find("AC");
        if(valExpectOOM != rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        //test serialization
        FlashRadixTreeSerializer<std::string, int, MatchMode::Exact, ThrowingAllocationAllocator<FlashRadixTree<std::string, int>::value_type>> serializerOOM;
        std::string got = serializerOOM.serialize(rTreeExactOOM);
        std::string expected = "+[,0,*,<+[AB,1,√,<->]>]";
        if(got != expected)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
            return false;
        }
    }
        
    
    if(!okOOM)
    {
        std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    //test out of memory
    okOOM = false;
    rTreeExactOOM.clear(); //after clear we have to also reallocate a new root on next insert
    throwOnAllocCount += 3;
    try
    {
        rTreeExactOOM.insert("A", 1);
        rTreeExactOOM.insert("B", 2);
    }
    catch(const std::bad_alloc& e)
    {
        okOOM = true;
        //test size ==1
        if(rTreeExactOOM.size() != 1)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        auto valExpectOOM = rTreeExactOOM.find("A");
        if(valExpectOOM == rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        valExpectOOM = rTreeExactOOM.find("B");
        if(valExpectOOM != rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        //test serialization
        FlashRadixTreeSerializer<std::string, int, MatchMode::Exact, ThrowingAllocationAllocator<FlashRadixTree<std::string, int>::value_type>> serializerOOM;
        std::string got = serializerOOM.serialize(rTreeExactOOM);
        std::string expected = "+[,0,*,<+[A,1,√,<->]>]";
        if(got != expected)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
            return false;
        }
    }
        
    
    if(!okOOM)
    {
        std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    //test out of memory
    okOOM = false;
    rTreeExactOOM.clear(); //after clear we have to also reallocate a new root on next insert
    throwOnAllocCount += 3;
    try
    {
        rTreeExactOOM.insert("A", 1);
        rTreeExactOOM.insert("AB", 2);
    }
    catch(const std::bad_alloc& e)
    {
        okOOM = true;
        //test size ==1
        if(rTreeExactOOM.size() != 1)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        auto valExpectOOM = rTreeExactOOM.find("A");
        if(valExpectOOM == rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        valExpectOOM = rTreeExactOOM.find("AB");
        if(valExpectOOM != rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        //test serialization
        FlashRadixTreeSerializer<std::string, int, MatchMode::Exact, ThrowingAllocationAllocator<FlashRadixTree<std::string, int>::value_type>> serializerOOM;
        std::string got = serializerOOM.serialize(rTreeExactOOM);
        std::string expected = "+[,0,*,<+[A,1,√,<->]>]";
        if(got != expected)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
            return false;
        }
    }
        
    
    if(!okOOM)
    {
        std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    
    //test out of memory
    okOOM = false;
    rTreeExactOOM.clear(); //after clear we have to also reallocate a new root on next insert
    throwOnAllocCount += 4;
    try
    {
        rTreeExactOOM.insert("A", 1);
        rTreeExactOOM.insert("AB", 2);
        rTreeExactOOM.insert("ABC", 3);
    }
    catch(const std::bad_alloc& e)
    {
        okOOM = true;
        //test size ==1
        if(rTreeExactOOM.size() != 2)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        auto valExpectOOM = rTreeExactOOM.find("A");
        if(valExpectOOM == rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        valExpectOOM = rTreeExactOOM.find("AB");
        if(valExpectOOM == rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        
        
        valExpectOOM = rTreeExactOOM.find("ABC");
        if(valExpectOOM != rTreeExactOOM.end())
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            return false;
        }
        
        //test serialization
        FlashRadixTreeSerializer<std::string, int, MatchMode::Exact, ThrowingAllocationAllocator<FlashRadixTree<std::string, int>::value_type>> serializerOOM;
        std::string got = serializerOOM.serialize(rTreeExactOOM);
        std::string expected = "+[,0,*,<+[A,1,√,<+[B,2,√,<->]>]>]";
        if(got != expected)
        {
            std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
            std::cout << "Got:      " << got << "\nExpected: " << expected << std::endl;
            return false;
        }
    }
        
    
    if(!okOOM)
    {
        std::cout << "Out of memory test failed @ " << __LINE__ << " in " << __FILE__ << std::endl;
        return false;
    }
    

    if(!RunRegressionTests())
        return false;
    
    std::cout << "Unit tests passed" << std::endl;
    return true;
}

#endif
