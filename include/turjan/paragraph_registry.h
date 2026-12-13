// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <array>
#include <compare>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace turjan {
struct Paragraph;

// Ordered paragraph references with value semantics. Snapshot copies share
// 256-reference blocks; mutable access isolates one block, never its paragraphs.
// Iterators are random access, not contiguous. Mutable borrows must not survive
// mutation or a subsequent registry copy. Structural changes invalidate iterators.
class ParagraphRegistry {
public:
    using value_type=std::shared_ptr<const Paragraph>;
    using size_type=std::size_t;
private:
    static constexpr size_type block_size=256;
    using Block=std::array<value_type,block_size>;
    std::vector<std::shared_ptr<Block>> blocks_;
    size_type size_=0;

    // Sharing ends at the changed reference block; authored paragraph objects
    // remain immutable and are replaced separately by the document command.
    Block& writable(size_type at) {
        auto& block=blocks_[at/block_size];
        if(block.use_count()!=1) block=std::make_shared<Block>(*block);
        return *block;
    }
    template<bool ReadOnly> class Position {
        friend class ParagraphRegistry;
        template<bool> friend class Position;
        using Owner=std::conditional_t<ReadOnly,const ParagraphRegistry,ParagraphRegistry>;
        Owner* owner_=nullptr;
        size_type at_=0;
        Position(Owner* owner,size_type at):owner_(owner),at_(at) {}
    public:
        using iterator_category=std::random_access_iterator_tag;
        using iterator_concept=std::random_access_iterator_tag;
        using value_type=ParagraphRegistry::value_type;
        using difference_type=std::ptrdiff_t;
        using reference=std::conditional_t<ReadOnly,const value_type&,value_type&>;
        using pointer=std::conditional_t<ReadOnly,const value_type*,value_type*>;
        Position()=default;
        template<bool Other> requires(ReadOnly && !Other)
        Position(const Position<Other>& other):owner_(other.owner_),at_(other.at_) {}
        reference operator*() const {return (*owner_)[at_];}
        pointer operator->() const {return std::addressof(**this);}
        reference operator[](difference_type delta) const {return *(*this+delta);}
        Position& operator++() {++at_;return *this;}
        Position operator++(int) {auto old=*this;++*this;return old;}
        Position& operator--() {--at_;return *this;}
        Position operator--(int) {auto old=*this;--*this;return old;}
        Position& operator+=(difference_type delta) {at_=size_type(difference_type(at_)+delta);return *this;}
        Position& operator-=(difference_type delta) {return *this+=-delta;}
        Position operator+(difference_type delta) const {auto copy=*this;return copy+=delta;}
        Position operator-(difference_type delta) const {auto copy=*this;return copy-=delta;}
        friend Position operator+(difference_type delta,Position at) {return at+=delta;}
        template<bool Other> difference_type operator-(const Position<Other>& other) const {return difference_type(at_)-difference_type(other.at_);}
        template<bool Other> bool operator==(const Position<Other>& other) const {return owner_==other.owner_ && at_==other.at_;}
        template<bool Other> auto operator<=>(const Position<Other>& other) const {return at_<=>other.at_;}
    };
public:
    using iterator=Position<false>;
    using const_iterator=Position<true>;
    ParagraphRegistry()=default;
    ParagraphRegistry(const ParagraphRegistry&)=default;
    ParagraphRegistry& operator=(const ParagraphRegistry&)=default;
    ParagraphRegistry(ParagraphRegistry&& other) noexcept:blocks_(std::move(other.blocks_)),size_(std::exchange(other.size_,0)) {}
    ParagraphRegistry& operator=(ParagraphRegistry&& other) noexcept {
        if(this!=&other) {blocks_=std::move(other.blocks_);size_=std::exchange(other.size_,0);}
        return *this;
    }
    ParagraphRegistry(std::vector<value_type> values) {reserve(values.size());for(auto& value:values) push_back(std::move(value));}
    ParagraphRegistry(std::initializer_list<value_type> values) {reserve(values.size());for(const auto& value:values) push_back(value);}
    ParagraphRegistry& operator=(std::vector<value_type> values) {ParagraphRegistry next(std::move(values));swap(next);return *this;}
    ParagraphRegistry& operator=(std::initializer_list<value_type> values) {ParagraphRegistry next(values);swap(next);return *this;}
    bool empty() const noexcept {return !size_;}
    size_type size() const noexcept {return size_;}
    const value_type& operator[](size_type at) const {return (*blocks_[at/block_size])[at%block_size];}
    value_type& operator[](size_type at) {return writable(at)[at%block_size];}
    const value_type& at(size_type at) const {if(at>=size_) throw std::out_of_range("Paragraph registry position");return (*this)[at];}
    value_type& at(size_type at) {if(at>=size_) throw std::out_of_range("Paragraph registry position");return (*this)[at];}
    const value_type& front() const {return (*this)[0];}
    value_type& front() {return (*this)[0];}
    const value_type& back() const {return (*this)[size_-1];}
    value_type& back() {return (*this)[size_-1];}
    iterator begin() {return {this,0};}
    iterator end() {return {this,size_};}
    const_iterator begin() const {return {this,0};}
    const_iterator end() const {return {this,size_};}
    const_iterator cbegin() const {return begin();}
    const_iterator cend() const {return end();}
    void clear() noexcept {blocks_.clear();size_=0;}
    void reserve(size_type count) {blocks_.reserve(count/block_size+bool(count%block_size));}
    void swap(ParagraphRegistry& other) noexcept {blocks_.swap(other.blocks_);std::swap(size_,other.size_);}
    // Allocate before changing the logical count, preserving the previous value
    // on failure. A partially occupied shared tail detaches like any other block.
    void push_back(value_type value) {
        if(size_%block_size==0) {
            auto block=std::make_shared<Block>();(*block)[0]=std::move(value);
            blocks_.push_back(std::move(block));
        } else writable(size_)[size_%block_size]=std::move(value);
        ++size_;
    }
    // Structural operations rebuild reference order privately. They are outside
    // the fixed single-paragraph typing path and retain atomic failure behavior.
    iterator insert(const_iterator at,value_type value) {
        if(at.owner_!=this || at.at_>size_) throw std::out_of_range("Paragraph insertion position");
        const auto offset=at.at_;ParagraphRegistry next;next.reserve(size_+1);
        for(size_type n=0;n<offset;++n) next.push_back(std::as_const(*this)[n]);
        next.push_back(std::move(value));
        for(size_type n=offset;n<size_;++n) next.push_back(std::as_const(*this)[n]);
        swap(next);return {this,offset};
    }
    iterator erase(const_iterator at) {return erase(at,at+1);}
    iterator erase(const_iterator first,const_iterator last) {
        if(first.owner_!=this || last.owner_!=this || first.at_>last.at_ || last.at_>size_) throw std::out_of_range("Paragraph erase positions");
        const auto offset=first.at_;ParagraphRegistry next;next.reserve(size_-(last.at_-first.at_));
        for(size_type n=0;n<offset;++n) next.push_back(std::as_const(*this)[n]);
        for(size_type n=last.at_;n<size_;++n) next.push_back(std::as_const(*this)[n]);
        swap(next);return {this,offset};
    }
    template<class Predicate> size_type erase_if(Predicate remove) {
        ParagraphRegistry next;next.reserve(size_);
        for(const auto& value:std::as_const(*this)) if(!remove(value)) next.push_back(value);
        const auto count=size_-next.size_;swap(next);return count;
    }
    bool operator==(const ParagraphRegistry& other) const {
        if(size_!=other.size_) return false;
        for(size_type block=0;block<blocks_.size();++block) if(blocks_[block]!=other.blocks_[block])
            for(size_type n=0;n<block_size && block*block_size+n<size_;++n)
                if((*blocks_[block])[n]!=(*other.blocks_[block])[n]) return false;
        return true;
    }
};
}
