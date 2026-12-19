//
//  FlashRadixTree.hpp
//
//  Created by Matthew Varendorff on 26/2/2024.
//
//  GNU GENERAL PUBLIC LICENSE
//  Version 3, 29 June 2007
//

#ifndef FlashRadixTree_hpp
#define FlashRadixTree_hpp

#include <iostream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <stack>
#ifdef USE_SPLAY_TREE
#include "SplayTree.hpp"
#endif
#include <concepts>
#include <sstream>
#include <algorithm>
#include <optional>



template <typename T, typename Alloc, typename... Args>
std::unique_ptr<T, std::function<void(T*)>> make_unique_alloc(Alloc alloc, Args&&... args)
{
    using AllocTraits = std::allocator_traits<Alloc>;
    using pointer = typename AllocTraits::pointer;

    // Allocate space for one object of type T
    pointer ptr = AllocTraits::allocate(alloc, 1);

    // Construct an object of type T with the provided arguments
    AllocTraits::construct(alloc, ptr, std::forward<Args>(args)...);

    // Create a custom deleter as a lambda function that captures the allocator by value
    auto deleter = [alloc](T* ptr) mutable {
        AllocTraits::destroy(alloc, ptr); // Call destructor
        AllocTraits::deallocate(alloc, ptr, 1); // Deallocate memory
    };

    // Define the deleter type
    using DeleterType = std::function<void(T*)>;

    // Create and return a unique_ptr with the custom deleter
    return std::unique_ptr<T, DeleterType>(ptr, deleter);
}



template<typename T>
concept IsBasicString = requires {
    typename T::traits_type;
    typename T::allocator_type;
    // Check if T is an instantiation of std::basic_string
    requires std::is_same_v<T, std::basic_string<typename T::value_type,
                                                 typename T::traits_type,
                                                 typename T::allocator_type>>;
};

template<typename T>
concept IsBasicStringView = requires {
    typename T::traits_type;
    // Check if T is an instantiation of std::basic_string_view
    requires std::is_same_v<T, std::basic_string_view<typename T::value_type,
                                                      typename T::traits_type>>;
};

template<typename T>
concept BasicStringOrBasicStringView = IsBasicString<T> || IsBasicStringView<T>;

// Concept to check if a type supports streaming with '<<'
template<typename T>
concept Streaming = requires(std::ostream& os, const T& t) {
    { os << t } -> std::convertible_to<std::ostream&>;
};

enum class MatchMode {
    Prefix,
    Exact
};

// Orders child edges by the same rule std::string uses to order keys (char_traits::lt, i.e. unsigned bytes
// for char), so iteration order matches std::string comparison for bytes >= 0x80 as well.
template <typename CharT>
struct FlashRadixTreeChildLess {
    constexpr bool operator()(const CharT& a, const CharT& b) const noexcept {
        return std::char_traits<CharT>::lt(a, b);
    }
};

template <BasicStringOrBasicStringView Key, Streaming Value, MatchMode MatchMode = MatchMode::Exact,
#ifdef USE_SPLAY_TREE
                    typename Allocator = std::allocator<std::unique_ptr<Value>>>
#else
                    typename Allocator = std::allocator<std::pair<const Key, std::unique_ptr<Value>>>>
#endif
class FlashRadixTree {
    enum class Sentinal { END, REND, NONE };

private:
    template<class Parent>
    struct FlashRadixTreeNodeBase
    {
        FlashRadixTreeNodeBase() = default;
        FlashRadixTreeNodeBase(bool isEndOfWord, Value&& value, const Key& prefix, Parent* parent)
        : isEndOfWord(isEndOfWord), value(std::move(value)), prefix(prefix), parent(parent)
        {};
        FlashRadixTreeNodeBase(bool isEndOfWord, const Value& value, const Key& prefix, Parent* parent)
        : isEndOfWord(isEndOfWord), value(value), prefix(prefix), parent(parent)
        {};
        
        //move and move assignment
        FlashRadixTreeNodeBase(FlashRadixTreeNodeBase&& other) noexcept
        {
            isEndOfWord = other.isEndOfWord;
            value = std::move(other.value);
            prefix = std::move(other.prefix);
            deleted = other.deleted;
            next = other.next;
            prev = other.prev;
            other.next = nullptr;
            other.prev = nullptr;
        }
        FlashRadixTreeNodeBase& operator=(FlashRadixTreeNodeBase&& other) noexcept
        {
            if(this != &other)
            {
                isEndOfWord = other.isEndOfWord;
                value = std::move(other.value);
                prefix = std::move(other.prefix);
                deleted = other.deleted;
                next = other.next;
                prev = other.prev;
                other.next = nullptr;
                other.prev = nullptr;
            }
            return *this;
        }
        bool constexpr operator==(const FlashRadixTreeNodeBase& other) const
        {
            return (isEndOfWord == other.isEndOfWord)
            && (prefix == other.prefix)
            && (deleted == other.deleted);
        }
        bool constexpr operator!=(const FlashRadixTreeNodeBase& other) const
        {
            return !(*this == other);
        }
        Key getFullKey() const
        {
            if(fullKey.has_value())
                return fullKey.value();
            
            //traverse up levels and prefix the key
            fullKey = prefix;
            if(parent == nullptr) {
                return fullKey.value();
            }
            //else traverse up the tree
            for(auto p = parent; p != nullptr; p = p->parent) {
                fullKey.value().insert(0, p->prefix);
            }
            return fullKey.value();
        }
        
        void setDeleted()  noexcept
        {
            deleted = true;
        }
        
        //must be called when this node's prefix or ancestry changes (e.g. it absorbs its only child)
        void invalidateFullKey() noexcept
        {
            fullKey.reset();
        }
        
        void clear()
        {
            isEndOfWord = false;
            value = Value();
            prefix = Key();
            deleted = false;
        }
        
        bool isEndOfWord = false;
        Value value = Value();
        Key prefix = Key();
        bool deleted = false;
        Parent* next = nullptr;
        Parent* prev = nullptr;
        Parent* parent = nullptr;
    private:
        mutable std::optional<std::string> fullKey;
    };
    
    class FlashRadixTreeNodeNoOwner;
    
    class FlashRadixTreeNode : public FlashRadixTreeNodeBase<FlashRadixTreeNode> {
        using BaseType = FlashRadixTreeNodeBase<FlashRadixTreeNode>;
    public:
        using TreeNodePtr = std::unique_ptr<FlashRadixTreeNode, std::function<void(FlashRadixTreeNode*)>>;
#ifdef USE_SPLAY_TREE
        using Children = SplayTree<std::make_unsigned_t<typename Key::value_type>, TreeNodePtr, Allocator>; //unsigned: bytes order like std::string
        Children children = Children(Allocator());
#else
        using Children = std::map<typename Key::value_type, TreeNodePtr, FlashRadixTreeChildLess<typename Key::value_type>>;//, Allocator>;
        Children children;
#endif
        
        FlashRadixTreeNode(const Key& prefix, Value&& value, FlashRadixTreeNode* parent)
        : BaseType(false, std::forward<Value>(value), prefix, parent)
        {};
        
        FlashRadixTreeNode(const Key& prefix, Value&& value, bool isEndOfWord, FlashRadixTreeNode* parent)
        : BaseType(isEndOfWord, std::forward<Value>(value), prefix, parent)
        {};
        
        FlashRadixTreeNode() = default;
        ~FlashRadixTreeNode() = default;
        FlashRadixTreeNode(const FlashRadixTreeNodeNoOwner& ) = delete;
        FlashRadixTreeNode( FlashRadixTreeNode&& other) noexcept
        : BaseType(std::move(other))
        {
            children = std::move(other.children);
        }
        //operators
        FlashRadixTreeNode& operator=(const FlashRadixTreeNode& ) = delete;
        FlashRadixTreeNode& operator=(FlashRadixTreeNode&& other) noexcept
        {
            if(this != &other)
            {
                BaseType::operator=(std::move(other));
                children = std::move(other.children);
            }
            return *this;
        }

        void clear()
        {
            children.clear();
            FlashRadixTreeNodeBase<FlashRadixTreeNode>::clear();
        }
    };
    
    class FlashRadixTreeNodeNoOwner : public FlashRadixTreeNodeBase<FlashRadixTreeNode>
    {
        using BaseType = FlashRadixTreeNodeBase<FlashRadixTreeNode>;
    public:
        using TreeNodePtr = FlashRadixTreeNode*;
#ifdef USE_SPLAY_TREE
        using Children = SplayTree<std::make_unsigned_t<typename Key::value_type>, TreeNodePtr, Allocator>; //unsigned: bytes order like std::string
        Children children = Children(Allocator());
#else
        using Children = std::map<typename Key::value_type, TreeNodePtr, FlashRadixTreeChildLess<typename Key::value_type>>;
        Children children;
#endif
        
        FlashRadixTreeNodeNoOwner(const Key& prefix, Value&& value, FlashRadixTreeNode* parent)
        : BaseType(false, std::forward<Value>(value), prefix, parent)
        {};
        
        FlashRadixTreeNodeNoOwner(const Key& prefix, const Value& value, bool isEndOfWord, FlashRadixTreeNode* parent)
        : BaseType(isEndOfWord, value, prefix, parent)
        {};
        
        FlashRadixTreeNodeNoOwner() = default;
        ~FlashRadixTreeNodeNoOwner() = default;
        FlashRadixTreeNodeNoOwner(const FlashRadixTreeNodeNoOwner& other)
        :BaseType(other)
        {
            children = other.children;
        }
        FlashRadixTreeNodeNoOwner( FlashRadixTreeNodeNoOwner&& other) noexcept
        : BaseType(std::move(other))
        {
            children = std::move(other.children);
        }
        //operators
        FlashRadixTreeNodeNoOwner& operator=(const FlashRadixTreeNodeNoOwner& other )
        {
            if(this != &other)
            {
                BaseType::operator=(other);
                children = other.children;
            }
            return *this;
        }
        
        FlashRadixTreeNodeNoOwner& operator=(FlashRadixTreeNodeNoOwner&& other) noexcept
        {
            if(this != &other)
            {
                BaseType::operator=(std::move(other));
                children = std::move(other.children);
            }
            return *this;
        }
    };
public:
    using value_type = FlashRadixTreeNode;
    using value_type_pointer = value_type*;
    using const_value_type_pointer = const value_type*;
    using value_type_reference = value_type&;
    using const_value_type_reference = const value_type&;
    using ValueType = Value;
    using pair_type = std::pair<Key, Value>;

private:

    
    enum class IteratorDirection { FORWARD, REVERSE};
    enum class IteratorConstness { CONST, NON_CONST};
    template<IteratorDirection Direction, IteratorConstness constness = IteratorConstness::NON_CONST>
    class XFlashRadixTreeIterator
    {
    private:
        using tree_pointer = std::conditional_t<constness == IteratorConstness::CONST, const FlashRadixTree*, FlashRadixTree*>;
        using value_type_pointer = std::conditional_t<constness == IteratorConstness::CONST, const value_type*, value_type*>;
        using value_type_reference = std::conditional_t<constness == IteratorConstness::CONST, const value_type&, value_type&>;
        using value = std::conditional_t<constness == IteratorConstness::CONST, const XFlashRadixTreeIterator, XFlashRadixTreeIterator>;
        using pointer = std::conditional_t<constness == IteratorConstness::CONST, const XFlashRadixTreeIterator*, XFlashRadixTreeIterator*>;
        using reference = std::conditional_t<constness == IteratorConstness::CONST, const XFlashRadixTreeIterator&, XFlashRadixTreeIterator&>;
        
        value_type_pointer _node = nullptr;
        tree_pointer _tree = nullptr;
        bool _end = true;
        XFlashRadixTreeIterator(value_type_pointer node, tree_pointer tree)
        : _node(node), _tree(tree), _end(node == nullptr || tree == nullptr)
        {}
    public:
        XFlashRadixTreeIterator() noexcept = default;
        ~XFlashRadixTreeIterator() = default;
        
        // Default copy constructor - used for same type
        XFlashRadixTreeIterator(const XFlashRadixTreeIterator& other) noexcept = default;
        
        XFlashRadixTreeIterator(XFlashRadixTreeIterator&& other) noexcept
        {
            _node = other._node;
            _tree = other._tree;
            _end = other._end;
            other._node = nullptr;
            other._tree = nullptr;
            other._end = true;
        }

        // Default copy assignment operator - used for same type
        XFlashRadixTreeIterator& operator=(const XFlashRadixTreeIterator& other) noexcept = default;

        // Prevent cross-direction copying and assignment using a deleted function template
        template<IteratorDirection OtherDirection>
        XFlashRadixTreeIterator(const XFlashRadixTreeIterator<OtherDirection>&) = delete;
       
        template<IteratorDirection OtherDirection>
        XFlashRadixTreeIterator& operator=(const XFlashRadixTreeIterator<OtherDirection>&) = delete;
        
        //converter functions to convert form forward to reverse and vice versa
        //template<IteratorDirection OtherDirection>
        auto get_other_direction() const  noexcept {
            if constexpr (Direction == IteratorDirection::FORWARD) {
                return XFlashRadixTreeIterator<IteratorDirection::REVERSE>(_node, _tree);
            } else {
                return XFlashRadixTreeIterator<IteratorDirection::FORWARD>(_node, _tree);
            }
        }

        
        
        XFlashRadixTreeIterator& operator++()  noexcept
        {
            if constexpr (Direction == IteratorDirection::FORWARD) {
                do{
                    _node = _node->next;
                }while(_node != nullptr && (!_node->isEndOfWord || _node->deleted));
            }
            else {
                do{
                    _node = _node->prev;
                }while(_node != nullptr && (!_node->isEndOfWord || _node->deleted));
            }
            _end = _node == nullptr;
            return *this;
        }
        XFlashRadixTreeIterator& operator--()  noexcept
        {
            if(_node == nullptr)
            {
                //decrementing end() (or rend()) yields the last element in iteration order
                if(_tree != nullptr)
                {
                    if constexpr (Direction == IteratorDirection::FORWARD)
                        _node = _tree->_getMaximum();
                    else
                        _node = _tree->_getMinimum();
                }
                _end = _node == nullptr;
                return *this;
            }
            if constexpr (Direction == IteratorDirection::FORWARD) {
                do{
                    _node = _node->prev;
                }while(_node != nullptr && (!_node->isEndOfWord || _node->deleted));
            }
            else {
                do{
                    _node = _node->next;
                }while(_node != nullptr && (!_node->isEndOfWord || _node->deleted));
            }
            _end = _node == nullptr;
            return *this;
        }
        
        XFlashRadixTreeIterator operator++(int)  noexcept
        {
            XFlashRadixTreeIterator tmp = *this;
            ++(*this);
            return tmp;
        }
        
        XFlashRadixTreeIterator operator--(int)  noexcept
        {
            XFlashRadixTreeIterator tmp = *this;
            --(*this);
            return tmp;
        }
        
        bool operator==(const XFlashRadixTreeIterator& other) const
        {
            if(_tree != other._tree)
                return false;
            if(_end && other._end)
                return true;
            if(_node == nullptr && other._node == nullptr)
                return true;
            if(_node == nullptr || other._node == nullptr)
                return false;
            return _node == other._node; //identity: distinct nodes can have equal prefixes
        }
        bool operator!=(const XFlashRadixTreeIterator& other) const
        {
            return !(*this == other);
        }
        
        constexpr value_type_pointer operator->()
        {
            return _node;
        }
        constexpr value_type_reference operator*()
        {
            return *_node;
        }
        friend class FlashRadixTree;
    };
public:
    
    using iterator = XFlashRadixTreeIterator<IteratorDirection::FORWARD>;
    using reverse_iterator = XFlashRadixTreeIterator<IteratorDirection::REVERSE>;
    using const_iterator = XFlashRadixTreeIterator<IteratorDirection::FORWARD, IteratorConstness::CONST>;
    using const_reverse_iterator = XFlashRadixTreeIterator<IteratorDirection::REVERSE, IteratorConstness::CONST>;
    
    using size_type = size_t;
    
    using TreeNodeAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<FlashRadixTreeNode>;
    using UniquePtrAlloc = std::unique_ptr<FlashRadixTreeNode, std::function<void(FlashRadixTreeNode*)>>;
private:
    TreeNodeAllocator _nodeAllocator;
    UniquePtrAlloc _root;
    FlashRadixTreeNode* _firstWord = nullptr;
    const iterator _endIt = iterator(nullptr, this);
    const const_iterator _cendIt = const_iterator(nullptr, this);
    const reverse_iterator _rendIt = reverse_iterator(nullptr, this);
    const const_reverse_iterator _crendIt = const_reverse_iterator(nullptr, this);
    size_type _size = 0;
public:
    
    FlashRadixTree(const Allocator& alloc = Allocator())  noexcept
    : _nodeAllocator(alloc),
    _root(make_unique_alloc<FlashRadixTreeNode>(_nodeAllocator))
    {
    }
    ~FlashRadixTree() {
        clear();
    }
    
    FlashRadixTree(const FlashRadixTree& ) = delete;
    FlashRadixTree(FlashRadixTree&& other) noexcept
    : _nodeAllocator(std::move(other._nodeAllocator)), _root(std::move(other._root)), _firstWord(other._firstWord), _size(other._size) {
        other._firstWord = nullptr;
        other._size = 0;
    }
    
    FlashRadixTree& operator=(FlashRadixTree&& other) noexcept {
        if(this != &other) {
            clear();
            _nodeAllocator = std::move(other._nodeAllocator);
            _root = std::move(other._root);
            _firstWord = other._firstWord;
            _size = other._size;
            other._firstWord = nullptr;
            other._size = 0;
        }
        return *this;
    }
    
    constexpr const_iterator getRoot() const noexcept {
        return const_iterator(_root.get(), this);
    }
    
    constexpr iterator getRoot() noexcept{
        return iterator(_root.get(), this);
    }
    
    
    constexpr size_type size() const  noexcept {
        return _size;
    }
    
    iterator begin()  noexcept {
        const auto node =  _getMinimum();
        if(node == nullptr) {
            return _endIt;
        }
        return iterator(node, this);
    }
    
    const_iterator begin() const  noexcept {
        const auto node =  _getMinimum();
        if(node == nullptr) {
            return _cendIt;
        }
        return const_iterator(node, this);
    }
    
    const_iterator cbegin() const  noexcept {
        return begin();
    }
    
    constexpr const iterator& end()  noexcept {
        return _endIt;
    }
    
    constexpr const const_iterator& end() const  noexcept {
        return _cendIt;
    }
    
    constexpr const const_iterator& cend() const  noexcept {
        return _cendIt;
    }
    
    reverse_iterator rbegin()  noexcept {
        const auto node =  _getMaximum(_root.get());
        if(node == nullptr) {
            return _rendIt;
        }
        return reverse_iterator(node, this);
    }
    
    const_reverse_iterator rbegin() const  noexcept {
        const auto node =  _getMaximum(_root.get());
        if(node == nullptr) {
            return _crendIt;
        }
        return const_reverse_iterator(node, this);
    }
    
    const_reverse_iterator crbegin() const  noexcept {
        return rbegin();
    }
    
    constexpr const reverse_iterator& rend() noexcept {
        return _rendIt;
    }
    
    constexpr const const_reverse_iterator& rend() const noexcept {
        return _crendIt;
    }
    
    constexpr const const_reverse_iterator& crend() const noexcept {
        return _crendIt;
    }
    
    const_iterator find(const Key& key) const {
        auto node = _find(key);
        if(node == nullptr) {
            return end();
        }
        return const_iterator(node, this);
    }
    
    iterator find(const Key& key) {
        auto node = _find(key);
        if(node == nullptr) {
            return end();
        }
        return iterator(const_cast<value_type_pointer>(node), this);
    }
    
    bool contains(const Key& key) const {
        return _find(key) != nullptr;
    }
    
    iterator operator[](const Key& key) { //untested
        throw ("Not yet tested");
        auto it = get(key);
        if(it == nullptr) {
            return insert(key, Value());
        }
        return it;
    }
    
    const_value_type_pointer get(const Key& key) const {
        return _find(key);
    }
    
    value_type_pointer get(const Key& key) {
        return _find(key);
    }
    
    
    iterator insert(const Key& key, Value&& value) {
        auto node = _insert(key, std::move(value));
        if(node == nullptr) {
            return end();
        }
        return iterator(node, this);
    }
    
    std::pair<iterator, bool> insert( pair_type&& value) //untested
    {
        throw ("Not yet tested");
        auto node = _insert(value.first, std::move(value.second));
        if(node == nullptr) {
            return {end(), false};
        }
        return {iterator(node, this), true};
    }
    
    template<class... Args>
    std::pair<iterator, bool> emplace(Args&&... args) { //untested
        throw ("Not yet tested");
        return insert(pair_type(std::forward<Args>(args)...));
    }
    
        
    //_erase() requires the function append() which will not work on a string_view.
    //in which case we use mark_erase()
    bool erase(const Key& key)
    {
        if constexpr(IsBasicString<Key>)
            return _erase(key);
        else
            return _mark_erase(key);
    }
    
    void print() const  {
        _printRecursively(' ', _root.get(), 0);
        std::cout << std::endl;
    }

    constexpr bool empty() const noexcept{
        return _size == 0;
    }
    
    //delete all items non recursively
    void clear()  {
        if(_root != nullptr)
            _root->clear();
        _root = nullptr;
        _size = 0;
        _firstWord = nullptr;
    }
        
private:
    value_type_pointer _insert(const Key& key, Value&& value)
    {
        //Set once an edge has been split without the key being stored yet. The only thing which can throw after that
        //is the allocation of the leaf, in which case the split is undone exactly (see the catch block).
        FlashRadixTreeNode* splitNode = nullptr;
        FlashRadixTreeNode* splitParent = nullptr;
        Key splitEdge = Key();
        typename Key::value_type splitEdgeKey = typename Key::value_type();
        
        if (_root == nullptr) {
            // If the root doesn't exist, create it.
            _root = make_unique_alloc<FlashRadixTreeNode>(_nodeAllocator);
        }
        
        try
        {
            FlashRadixTreeNode* currentNode = _root.get();
            FlashRadixTreeNode* inserted = nullptr;
            Key remaining = key;
            
            while (!remaining.empty()) {
                const typename FlashRadixTreeNode::Children::iterator& it = currentNode->children.find(remaining[0]);
                
                if( it != currentNode->children.end()) {
                    // Found a common prefix, split the edge if necessary
                    const typename Key::value_type edgeKey = it->first;
                    FlashRadixTreeNode* childNode = it->second.get();
                    const Key& edge = childNode->prefix; // Assuming first is the key in the SplayTree
                    
                    // Determine the common prefix length
                    size_t commonPrefixLength = 0;
                    bool lineIsWholePrefix = false;
                    while (commonPrefixLength < remaining.size() && commonPrefixLength < edge.size()
                           && remaining[commonPrefixLength] == edge[commonPrefixLength]) {
                        ++commonPrefixLength;
                        lineIsWholePrefix = commonPrefixLength == remaining.size();
                    }
                    
                    if (commonPrefixLength < edge.length()) {
                        // Split the edge
                        const Key& commonPrefix = edge.substr(0, commonPrefixLength);
                        const Key& suffixEdge = edge.substr(commonPrefixLength);
                        
                        
                        // Create a new node for the common prefix
                        auto newChild = make_unique_alloc<FlashRadixTreeNode>(_nodeAllocator, commonPrefix, std::move((lineIsWholePrefix ? std::forward<Value>(value) : Value())), lineIsWholePrefix, currentNode);
                        inserted = newChild.get();
                        
                        // The new node should adopt the existing child node.
                        // Reserve its slot first: nothing has been modified yet if this throws, and the
                        // steps after it cannot throw.
                        typename FlashRadixTreeNode::Children::iterator adoptSlot;
#if defined( USE_SPLAY_TREE)
                        adoptSlot = newChild->children.insert(suffixEdge[0], typename FlashRadixTreeNode::TreeNodePtr());
#else
                        adoptSlot = newChild->children.emplace(suffixEdge[0], typename FlashRadixTreeNode::TreeNodePtr()).first;
#endif
                        if(!lineIsWholePrefix)
                            splitEdge = edge; //what the old child's prefix was, for undoing the split
                        adoptSlot->second = std::move(it->second);
                        childNode->prefix = suffixEdge;
                        childNode->parent = newChild.get();
                        
                        // Insert the new child with the common prefix in the current node's children
                        auto itNewChild = currentNode->children.find(edgeKey);
                        itNewChild->second = std::move(newChild);
                        if(!lineIsWholePrefix)
                        {
                            splitNode = itNewChild->second.get();
                            splitParent = currentNode;
                            splitEdgeKey = edgeKey;
                        }
                        currentNode = itNewChild->second.get();
                        
                        //only a word node lives in the linked list. The split node precedes everything below it.
                        //(the old child keeps its own place in the list)
                        if(lineIsWholePrefix)
                            _linkWord(currentNode);
                    } else {
                        // Entire edge is a common prefix, proceed with the child node
                        currentNode = childNode;
                        if(commonPrefixLength == remaining.size())
                        {
                            //the key ends exactly at this node
                            if(currentNode->isEndOfWord)
                            {
                                if(currentNode->deleted)
                                {
                                    //if the current node is deleted, then we can insert the value here
                                    currentNode->value = std::move(value);
                                    currentNode->deleted = false;
                                    inserted = currentNode;
                                }
                                //else the key already exists
                            }
                            else
                            {
                                //an interior node which was not a word becomes one
                                currentNode->value = std::move(value);
                                currentNode->isEndOfWord = true;
                                _linkWord(currentNode);
                                inserted = currentNode;
                            }
                        }
                    }
                    
                    // Update the remaining part of the key to insert
                    remaining = remaining.substr(commonPrefixLength);
                } else {
                    // No common prefix found, create a new edge for the remaining part of the key
                    auto newNode = make_unique_alloc<FlashRadixTreeNode>(_nodeAllocator, remaining, std::forward<Value>(value), currentNode);
                    const auto newKey = remaining[0];
#if defined( USE_SPLAY_TREE)
                    auto itNewNode = currentNode->children.insert(newKey, std::move(newNode));
                    inserted = itNewNode->second.get();
                    itNewNode->second->isEndOfWord = true;
#else
                    auto itNewNode = currentNode->children.emplace(newKey, std::move(newNode));
                    inserted = itNewNode.first->second.get();
                    itNewNode.first->second->isEndOfWord = true;
#endif
                    _linkWord(inserted);
                    
                    
                    // As we've inserted the rest of the key, we're done
                    remaining = Key();
                    currentNode = inserted;
                }
            }
            if(inserted == nullptr)
                return nullptr;
            else
            {
                ++_size;
                return inserted;
            }
        }
        catch (const std::bad_alloc&)
        {
            if(splitNode != nullptr)
            {
                //undo the split: hand the old child back to the parent in place of the split node
#if defined( USE_SPLAY_TREE)
                auto oldChild = std::move(splitNode->children.getMinimum()->second);
#else
                auto oldChild = std::move(splitNode->children.begin()->second);
#endif
                oldChild->prefix = splitEdge;
                oldChild->parent = splitParent;
                splitParent->children.find(splitEdgeKey)->second = std::move(oldChild); //frees the split node
            }
            throw std::bad_alloc();
        }
    }
    
    value_type_pointer _find(const Key& key) const
    {
        if constexpr( MatchMode == MatchMode::Exact)
            return _findExact(key);
        else
            return _findPrefix(key);
    }
    
    value_type_pointer _findExact(const Key& key) const {
        if (key.empty()) {
            return nullptr; // An empty key cannot be found.
        }
        
        value_type_pointer currentNode = _root.get();
        auto keyPrefix = key[0];
        Key remaining = key;
        size_t seen = 0;
        while( currentNode != nullptr)
        {
#if defined( USE_SPLAY_TREE)
            const auto it = currentNode->children.get(keyPrefix);
            if(it != nullptr)
#else
            const auto it = currentNode->children.find(keyPrefix);
            if(it != currentNode->children.end())
#endif
            {
                currentNode = it->second.get();
                if(!remaining.starts_with(currentNode->prefix))
                {
                    return nullptr;
                }
                else if(currentNode->isEndOfWord && remaining == currentNode->prefix)
                {
                    if(currentNode->deleted)
                        return nullptr;
                    else
                        return currentNode;
                }
                else if( key.size() > (seen += currentNode->prefix.size()) )
                {
                    //we look for children below looking at the next possible prefix
                    keyPrefix = key[seen];
                    remaining = key.substr(seen);
                }
                else
                    return nullptr; //key ends on a node which is not a word
            }
            else
                return nullptr; //assume doesn't exist
            
        }
        return nullptr;
    }
    
    value_type_pointer _findPrefix(const Key& key) const {
        if (key.empty()) {
            return nullptr; // An empty key cannot be found.
        }
        
        value_type_pointer currentNode = _root.get();
        auto keyPrefix = key[0];
        size_t seen = 0;
        while( currentNode != nullptr)
        {
#if defined( USE_SPLAY_TREE)
            const auto it = currentNode->children.get(keyPrefix);
            if(it != nullptr)
#else
            const auto it = currentNode->children.find(keyPrefix);
            if(it != currentNode->children.end())
#endif
            {
                currentNode = it->second.get();
                const size_t remainingSize = key.size() - seen;
                if(currentNode->isEndOfWord &&
                   (currentNode->children.empty() ||//if there are no children below this key we have our winner
                    currentNode->prefix.size() == remainingSize)) //if the prefix is the same size as the remaining key we can match on that also
                {
                    if(currentNode->deleted)
                        return nullptr;
                    else
                        return currentNode;
                }
                else if( key.size() > (seen += currentNode->prefix.size()) )
                {
                    //we look for children below looking at the next possible prefix
                    keyPrefix = key[seen];
                }
                else
                    return nullptr; //key ends on a node which is not a word
            }
            else
                return nullptr; //assume doesn't exist
            
        }
        return nullptr;
    }
    
    
    void _printRecursively(const typename Key::value_type& key, FlashRadixTreeNode* node, int level) const {
        if (node == nullptr) {
            return;
        }
        
        for (int i = 0; i < level; ++i) {
            std::cout << "  ";
        }
        
        std::cout << "K: " << key << " P: " << node->prefix << " (" << node->value << ")" << " is EOW " << (node->isEndOfWord ? "Yes" : "No") << std::endl;
        
#if defined( USE_SPLAY_TREE)
        for(const auto& it : node->children)
        {
            _printRecursively(it.first, it.second.get(), level + 1);
        }
#else
        for (const auto& it : node->children) {
            _printRecursively(it.first, it.second.get(), level + 1);
        }
#endif
    }
  
        
        
    bool _mark_erase(const Key& key)
    {
        auto found = get(key);
        if (found == nullptr) {
            return false;
        }
        else
        {
            found->deleted = true;
            --_size;
            return true;
        }
    }
    
    bool _erase(const Key& key)  {
        if (key.empty() || _root == nullptr) {
            return false; // Cannot erase an empty key
        }

        FlashRadixTreeNode* currentNode = _root.get();
        FlashRadixTreeNode* parentNode = nullptr;
        Key remainingKey = key;

        // Step 1: Find the node
        while (currentNode != nullptr && !remainingKey.empty()) {
            parentNode = currentNode;
#if defined( USE_SPLAY_TREE)
            auto it = currentNode->children.get(remainingKey[0]);
            
            if (it == nullptr) {
#else
            auto it = currentNode->children.find(remainingKey[0]);
            if (it == currentNode->children.end()) {
#endif
                return false; // Key not found
            }

            const Key& nodePrefix = it->second->prefix;
            FlashRadixTreeNode* childNode = it->second.get();

            if (remainingKey.starts_with(nodePrefix)) {
                // Prefix matches, move to the next node
                const auto nodePrefixSize = nodePrefix.size();
                remainingKey = remainingKey.substr(nodePrefixSize);
                currentNode = childNode;
            } else {
                // Prefix does not match the remaining key
                return false; // Key not found
            }
        }

        // If the end of the key has been reached and it's not marked as an end of a word, the key does not exist
        if (currentNode == nullptr || !currentNode->isEndOfWord) {
            return false;
        }

        // Step 2: unmark the end of the word and take the node out of the linked list of words
        _unlinkWord(currentNode);
        currentNode->isEndOfWord = false;
        --_size;

        // If the current node has has more than one child then we're done
        if (currentNode->children.size() > 1) {
            return true;
        }

        // Step 3: Clean up the tree
        if (currentNode->children.empty())
        {
            // Remove the leaf node (this frees it, so currentNode must not be used afterwards)
            parentNode->children.erase(currentNode->prefix[0]);
            
            // If the parent is left with a single child and is not a word (and is not the root) we can compress
            if (parentNode != _root.get() && !parentNode->isEndOfWord && parentNode->children.size() == 1)
                _absorbOnlyChild(parentNode);
        }
        else
        {
            // One child left, which can be merged into this node
            _absorbOnlyChild(currentNode);
        }
        return true;
    }
    
    //Links a word node into the list of word nodes in key order. The node must already be in the tree.
    void _linkWord(FlashRadixTreeNode* node) noexcept
    {
        auto* prev = _prevWordNode(node);
        auto* next = prev ? prev->next : _firstWord;
        node->prev = prev;
        node->next = next;
        if(prev)
            prev->next = node;
        else
            _firstWord = node;
        if(next)
            next->prev = node;
    }
    
    void _unlinkWord(FlashRadixTreeNode* node) noexcept
    {
        if(node->prev)
            node->prev->next = node->next;
        else if(_firstWord == node)
            _firstWord = node->next;
        if(node->next)
            node->next->prev = node->prev;
        node->prev = nullptr;
        node->next = nullptr;
    }
    
    //The nearest word node before 'node' in key order, found from the structure of the tree. Does not need the
    //node to be in the list.
    FlashRadixTreeNode* _prevWordNode(const FlashRadixTreeNode* node) const noexcept
    {
        for(const FlashRadixTreeNode* current = node; current->parent != nullptr; current = current->parent)
        {
            FlashRadixTreeNode* parent = current->parent;
            //a previous sibling's subtree comes entirely before us. Its last node is always a word (a leaf)
            if(auto* sibling = _prevSibling(parent, current->prefix[0]))
                return _lastInSubtree(sibling);
            //no previous sibling, so the parent itself comes directly before us (if it is a word)
            if(parent->isEndOfWord)
                return parent;
        }
        return nullptr;
    }
    
    //the child of 'parent' with the largest key smaller than 'key'
    FlashRadixTreeNode* _prevSibling(FlashRadixTreeNode* parent, const typename Key::value_type& key) const noexcept
    {
#if defined( USE_SPLAY_TREE)
        auto* found = parent->children.getPredecessor(static_cast<std::make_unsigned_t<typename Key::value_type>>(key));
        return found ? found->second.get() : nullptr;
#else
        auto it = parent->children.lower_bound(key);
        if(it == parent->children.begin())
            return nullptr;
        return std::prev(it)->second.get();
#endif
    }
    
    FlashRadixTreeNode* _lastChild(FlashRadixTreeNode* node) const noexcept
    {
#if defined( USE_SPLAY_TREE)
        auto* last = node->children.getMaximum();
        return last ? last->second.get() : nullptr;
#else
        return node->children.empty() ? nullptr : node->children.rbegin()->second.get();
#endif
    }
    
    //the last node in key order of the subtree (including node itself)
    FlashRadixTreeNode* _lastInSubtree(FlashRadixTreeNode* node) const noexcept
    {
        while(auto* last = _lastChild(node))
            node = last;
        return node;
    }
    
    //'node' is not a word and has exactly one child: merge the child into it (the child is freed)
    void _absorbOnlyChild(FlashRadixTreeNode* node)
    {
#if defined( USE_SPLAY_TREE)
        auto remainingChild = std::move(node->children.getMinimum()->second);
#else
        auto remainingChild = std::move(node->children.begin()->second);
#endif
        //the merged node takes the word list position of the child
        if(remainingChild->isEndOfWord)
        {
            node->prev = remainingChild->prev;
            node->next = remainingChild->next;
            if(node->prev)
                node->prev->next = node;
            else if(_firstWord == remainingChild.get())
                _firstWord = node;
            if(node->next)
                node->next->prev = node;
        }
        
        node->prefix.append(remainingChild->prefix);
        node->value = remainingChild->value;
        node->isEndOfWord = remainingChild->isEndOfWord;
        node->deleted = remainingChild->deleted;
        node->children.clear(); //drops the emptied slot of the child we took (SplayTree move assignment does not free)
        node->children = std::move(remainingChild->children); //overrride children.
        for(auto& child : node->children)
            child.second->parent = node;
        node->invalidateFullKey();
    }
    
    FlashRadixTreeNode* _getMinimum() const  noexcept
    {
        auto* node = _firstWord;
        while(node != nullptr && (!node->isEndOfWord || node->deleted))
            node = node->next;
        return node;
    }
       
    
    FlashRadixTreeNode* _getMaximum(FlashRadixTreeNode* root) const  noexcept
    {
        if(root == nullptr)
            return nullptr;
        
        auto* node = _lastInSubtree(root);
        //hunt backwards for a node which is not deleted
        while(node != nullptr && (!node->isEndOfWord || node->deleted))
            node = node->prev;
        return node;
    }
        
    FlashRadixTreeNode* _getMaximum() const noexcept
    {
        return _getMaximum(_root.get());
    }
    
    
    FlashRadixTreeNodeNoOwner _copyFromOwnerNode( FlashRadixTreeNode* node)
    {
        FlashRadixTreeNodeNoOwner newNode(node->prefix, node->value, node->isEndOfWord, node->parent);
        for(auto& it : node->children)
#if defined( USE_SPLAY_TREE)
            newNode.children.insert(it.first, it.second.get());
#else
            newNode.children.emplace(it.first, it.second.get());
#endif
        
        return newNode;
    }
    
    //move from current node to rollback node if the child existed prior to the insert op
    FlashRadixTreeNode _mergeFromNoOwnerNode( FlashRadixTreeNodeNoOwner& node, FlashRadixTreeNode* current)
    {
        FlashRadixTreeNode newNode( node.prefix, std::move(node.value), node.isEndOfWord, node.parent);
        for(auto& it :  node.children)
        {
#if defined( USE_SPLAY_TREE)
            auto found = current->children.get(it.first);
            if(found != nullptr)
                newNode.children.insert(it.first, std::move(found->second));
#else
            auto found = current->children.find(it.first);
            if(found != current->children.end())
                newNode.children.emplace(it.first, std::move(found->second));
#endif
            
        }
        return newNode;
    }
    
};



template <Streaming Key, Streaming Value, MatchMode FindMode = MatchMode::Exact,
#ifdef USE_SPLAY_TREE
            typename Allocator = std::allocator<std::unique_ptr<Value>>>
#else
            typename Allocator = std::allocator<std::pair<const Key, std::unique_ptr<Value>>>>
#endif
class FlashRadixTreeSerializer {
    
public:
    std::string serialize(const FlashRadixTree<Key, Value, FindMode, Allocator>& tree) {
        return serializeNode(&(*tree.getRoot()));
    }
    
    std::string format(const std::string& serialized) {
        //iterate though string and insert new lines and tabs to format according to grammar
        std::string formatted;
        int indent = 0;
        for (auto c : serialized) {
            if (c == '[') {
                formatted += c;
                formatted += '\n';
                indent++;
                for (int i = 0; i < indent; i++) {
                    formatted += '\t';
                }
            } else if (c == ']') {
                formatted += '\n';
                indent--;
                for (int i = 0; i < indent; i++) {
                    formatted += '\t';
                }
                formatted += c;
            } else {
                formatted += c;
            }
        }
        return formatted;
    }

private:
    std::string serializeNode( typename FlashRadixTree<Key, Value, FindMode, Allocator>::const_value_type_pointer node) const  {
        if(node == nullptr)
            return "";

        std::stringstream ss;
        ss << "+[" << node->prefix << "," << node->value << "," << (node->isEndOfWord ? "√": "*")  << (node->deleted ? "X" : "") << ",<";

        if(node->children.empty())
            ss << "-";
        else
        {
            bool first = true;
#ifdef USE_SPLAY_TREE
            for(const auto& it : node->children)
            {
                if (!first) {
                    ss << ",";
                }
                ss << serializeNode(it.second.get());
                first = false;
            }
#else
            for (const auto& childPair : node->children) {
                if (!first) {
                    ss << ",";
                }
                ss << serializeNode(childPair.second.get());
                first = false;
            }
#endif
        }
        
        ss << ">]";
        return ss.str();
    }
   
};

#endif /* FlashRadixTree */
