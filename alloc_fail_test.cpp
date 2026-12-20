//
//  alloc_fail_test.cpp
//  FlashRadixTree
//
//  GNU GENERAL PUBLIC LICENSE
//  Version 3, 29 June 2007
//
//  Injects a std::bad_alloc into every heap allocation (string buffers, map nodes, tree nodes) made by insert() and
//  erase(), and checks that a failed one leaves the tree exactly as it was. Three kinds of insert run, for std::string
//  and std::string_view keys:
//    - retry:    each insert is retried with the failure at allocation 0, 1, 2 ... until it succeeds.
//    - no retry: one failure point per insert, then on to the next key with the tree the failure left behind (a retry
//                would repair state which an undo got wrong, such as a stale parent pointer).
//    - aliased:  insert(node->prefix, ...), where the key is a view of the node's own edge, with and without failures.
//  Erase (RunErase) is swept the same way: the failure point is moved up through every allocation until the erase
//  completes. A failed insert must also leave the caller's value alone (RunValueKept).
//  This replaces the global operator new, so it is its own executable and not part of the main tests.
//

#include <cstdlib>
#include <new>

static long allowedAllocations = -1; // -1 = unlimited, otherwise the number of allocations still allowed

void* operator new(std::size_t size)
{
    if(allowedAllocations >= 0)
    {
        if(allowedAllocations == 0)
            throw std::bad_alloc();
        --allowedAllocations;
    }
    void* p = std::malloc(size ? size : 1);
    if(p == nullptr)
        throw std::bad_alloc();
    return p;
}

void operator delete(void* p) noexcept
{
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept
{
    std::free(p);
}

#include "FlashRadixTree.hpp"
#include <map>
#include <deque>
#include <random>
#include <iostream>
#include <iterator>
#include <algorithm>
#include <vector>

template <class Key>
static bool SameAsMap(FlashRadixTree<Key, int>& tree, const std::map<std::string, int>& ref)
{
    if(tree.size() != ref.size())
        return false;
    auto expected = ref.begin();
    for(auto it = tree.begin(); it != tree.end(); ++it, ++expected)
    {
        if(expected == ref.end())
            return false;
        if(std::string(it->getFullKey()) != expected->first || it->value != expected->second)
            return false;
    }
    if(expected != ref.end())
        return false;
    for(const auto& kv : ref)
    {
        auto found = tree.find(Key(kv.first));
        if(found == tree.end() || found->value != kv.second)
            return false;
    }
    return true;
}

//keys with long shared prefixes, long tails (heap strings) and a family of repeated characters (aliasing)
static std::string RandomKey(std::mt19937& rng)
{
    const std::string base = "the-quick-brown-fox-jumps-over-the-lazy-dog/0123456789";
    std::string key = base.substr(0, 1 + rng() % base.size());
    for(size_t tail = rng() % 4; tail > 0; --tail)
        key.push_back(char('a' + rng() % 3));
    if(rng() % 4 == 0)
        key += std::string(20 + rng() % 30, char('p' + rng() % 3));
    if(rng() % 3 == 0)
        key = std::string(1 + rng() % 25, 'a') + (rng() % 2 ? "b" : "");
    return key;
}

//Inserts 'stored' with the failure armed at the given allocation. Returns false if the tree was found to be wrong.
template <class Key>
static bool InsertWithFailure(FlashRadixTree<Key, int>& tree, std::map<std::string, int>& ref, const std::string& stored,
                              int value, long failAt, bool& threw)
{
    threw = false;
    allowedAllocations = failAt;
    try
    {
        auto it = tree.insert(Key(stored), int(value));
        allowedAllocations = -1;
        if(it != tree.end())
            ref[stored] = value;
    }
    catch(const std::bad_alloc&)
    {
        allowedAllocations = -1;
        threw = true;
    }
    return SameAsMap(tree, ref);
}

template <class Key>
static int Run(const char* name)
{
    long failures = 0;
    long aliasFailures = 0;
    long aliasInserted = 0;
    for(unsigned seed = 1; seed <= 60; ++seed)
    {
        for(int retry = 0; retry < 2; ++retry)
        {
            std::mt19937 rng(seed);
            std::deque<std::string> storage; //keeps string_view keys alive
            FlashRadixTree<Key, int> tree;
            std::map<std::string, int> ref;
            for(int i = 0; i < 120; ++i)
            {
                const std::string& stored = storage.emplace_back(RandomKey(rng));
                bool threw = false;
                if(retry)
                {
                    for(long failAt = 0; ; ++failAt)
                    {
                        if(!InsertWithFailure(tree, ref, stored, i, failAt, threw))
                        {
                            std::cout << name << " MISMATCH after failed insert, retry, seed " << seed << " key " << stored << " at " << failAt << std::endl;
                            return 1;
                        }
                        if(!threw)
                            break;
                        ++failures;
                    }
                }
                else
                {
                    //one failure point, then move on (later inserts walk the parent pointers)
                    if(!InsertWithFailure(tree, ref, stored, i, long(rng() % 7), threw))
                    {
                        std::cout << name << " MISMATCH after failed insert, no retry, seed " << seed << " key " << stored << std::endl;
                        return 1;
                    }
                    failures += threw;
                }
                
                //aliased insert: the key is a reference to a node's own prefix
                if(!retry && !ref.empty())
                {
                    auto pick = ref.begin();
                    std::advance(pick, rng() % ref.size());
                    auto node = tree.get(Key(pick->first));
                    const std::string expect(node->prefix);
                    const bool existed = ref.count(expect) != 0;
                    allowedAllocations = (rng() % 2) ? -1 : long(rng() % 6);
                    bool aliasThrew = false;
                    bool inserted = false;
                    try
                    {
                        inserted = tree.insert(node->prefix, int(1000 + i)) != tree.end();
                        allowedAllocations = -1;
                    }
                    catch(const std::bad_alloc&)
                    {
                        allowedAllocations = -1;
                        aliasThrew = true;
                        ++aliasFailures;
                    }
                    if(inserted)
                    {
                        if(existed)
                        {
                            std::cout << name << " alias insert of an existing key succeeded" << std::endl;
                            return 1;
                        }
                        ref[expect] = 1000 + i;
                        ++aliasInserted;
                    }
                    else if(!aliasThrew && !existed)
                    {
                        std::cout << name << " alias insert was refused" << std::endl;
                        return 1;
                    }
                    if(!SameAsMap(tree, ref))
                    {
                        std::cout << name << " MISMATCH after aliased insert, seed " << seed << " key " << expect << " threw " << aliasThrew << std::endl;
                        return 1;
                    }
                }
            }
        }
    }
    std::cout << name << ": ok, failures injected " << failures << ", aliased inserts " << aliasInserted
              << ", aliased inserts failed " << aliasFailures << std::endl;
    return 0;
}

//erase() allocates when a node merges into its only child (to make room for the joined prefix); it has to do that
//before it changes anything, so a failure leaves the tree as it was. Both ways a node comes to merge are covered:
//the erased word has one child left, and the erased leaf leaves its parent with one child.
static int RunErase()
{
    long failures = 0;
    for(unsigned seed = 0; seed <= 60; ++seed)
    {
        std::mt19937 rng(seed);
        FlashRadixTree<std::string, int> tree;
        std::map<std::string, int> ref;
        if(seed == 0)
            ref = {{"abcdefgh", 1}, {"abcdefghijklmnopqrstuvwxyz", 2}, {"zz", 3}}; //word with one long child
        else if(seed == 1)
            ref = {{"abcdefghX", 1}, {"abcdefghijklmnopqrstuvwxyz", 2}, {"zz", 3}}; //leaf beside a long child
        else
            for(int i = 0; i < 120; ++i)
                ref[RandomKey(rng)] = i;
        for(const auto& kv : ref)
            tree.insert(kv.first, int(kv.second));
        std::vector<std::string> order;
        for(const auto& kv : ref)
            order.push_back(kv.first);
        std::shuffle(order.begin(), order.end(), rng);
        for(const auto& key : order)
        {
            for(long failAt = 0; ; ++failAt)
            {
                bool threw = false;
                allowedAllocations = failAt;
                try
                {
                    if(!tree.erase(key))
                    {
                        std::cout << "erase of a present key returned false, seed " << seed << std::endl;
                        return 1;
                    }
                    allowedAllocations = -1;
                }
                catch(const std::bad_alloc&)
                {
                    allowedAllocations = -1;
                    threw = true;
                    ++failures;
                }
                if(!threw)
                    ref.erase(key);
                if(!SameAsMap(tree, ref))
                {
                    std::cout << "MISMATCH after erase, seed " << seed << " key " << key << " threw " << threw << std::endl;
                    return 1;
                }
                if(!threw)
                    break;
            }
        }
    }
    if(failures == 0)
    {
        std::cout << "erase never hit a failure" << std::endl;
        return 1;
    }
    std::cout << "erase: ok, failures injected " << failures << std::endl;
    return 0;
}

//A failed insert must not take the value out of the caller's hands (a value which is moved from at the wrong time is
//lost when the insert throws)
static int RunValueKept()
{
    const std::string original = "a value which is long enough to live on the heap";
    long failures = 0;
    for(unsigned seed = 1; seed <= 30; ++seed)
    {
        std::mt19937 rng(seed);
        FlashRadixTree<std::string, std::string> tree;
        for(int i = 0; i < 60; ++i)
        {
            const std::string key = RandomKey(rng);
            for(long failAt = 0; ; ++failAt)
            {
                std::string value = original;
                bool threw = false;
                allowedAllocations = failAt;
                try
                {
                    tree.insert(key, std::move(value));
                    allowedAllocations = -1;
                }
                catch(const std::bad_alloc&)
                {
                    allowedAllocations = -1;
                    threw = true;
                    ++failures;
                }
                if(threw && value != original)
                {
                    std::cout << "a failed insert took the caller's value, seed " << seed << " key " << key << std::endl;
                    return 1;
                }
                if(!threw)
                    break;
            }
            const auto* node = tree.get(key);
            if(node == nullptr || node->value != original)
            {
                std::cout << "wrong value stored, seed " << seed << " key " << key << std::endl;
                return 1;
            }
        }
    }
    std::cout << "value kept: ok, failures injected " << failures << std::endl;
    return 0;
}

int main()
{
    const int result = Run<std::string>("string") | Run<std::string_view>("string_view") | RunErase() | RunValueKept();
    if(result == 0)
        std::cout << "Allocation failure sweep passed" << std::endl;
    return result;
}
