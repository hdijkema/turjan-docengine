// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <memory>
#include <vector>
#include <utility>

namespace turjan {
// Value semantics over a standard vector: immutable revisions share storage;
// obtaining mutable access first isolates the complete owning vector. Borrowed
// references/iterators must not survive mutation or a subsequent value copy.
template<class T> class SharedVector {
    std::shared_ptr<std::vector<T>> values_;
    const std::vector<T>& read() const noexcept {
        static const std::vector<T> empty;
        return values_ ? *values_ : empty;
    }
public:
    using value_type=T;
    using size_type=typename std::vector<T>::size_type;
    using iterator=typename std::vector<T>::iterator;
    using const_iterator=typename std::vector<T>::const_iterator;
    using reverse_iterator=typename std::vector<T>::reverse_iterator;
    using const_reverse_iterator=typename std::vector<T>::const_reverse_iterator;
    SharedVector()=default;
    SharedVector(std::vector<T> values):values_(std::make_shared<std::vector<T>>(std::move(values))) {}
    SharedVector(std::initializer_list<T> values):SharedVector(std::vector<T>(values)) {}
    template<class Iterator> SharedVector(Iterator first,Iterator last):SharedVector(std::vector<T>(first,last)) {}
    explicit SharedVector(size_type size):SharedVector(std::vector<T>(size)) {}
    SharedVector(size_type size,const T& value):SharedVector(std::vector<T>(size,value)) {}
    SharedVector& operator=(std::vector<T> values) {values_=std::make_shared<std::vector<T>>(std::move(values));return *this;}
    SharedVector& operator=(std::initializer_list<T> values) {return *this=std::vector<T>(values);}
    // Detach before returning mutable storage; allocation failure preserves both
    // values. General topology commands may deliberately request vector access.
    std::vector<T>& write() {
        if(!values_) values_=std::make_shared<std::vector<T>>();
        else if(values_.use_count()!=1) values_=std::make_shared<std::vector<T>>(*values_);
        return *values_;
    }
    operator const std::vector<T>&() const noexcept {return read();}
    operator std::vector<T>&() {return write();}
    bool shares_storage(const SharedVector& other) const noexcept {return values_==other.values_;}
    bool empty() const noexcept {return read().empty();}
    size_type size() const noexcept {return read().size();}
    size_type capacity() const noexcept {return read().capacity();}
    const T& operator[](size_type at) const {return read()[at];}
    T& operator[](size_type at) {return write()[at];}
    const T& at(size_type at) const {return read().at(at);}
    T& at(size_type at) {return write().at(at);}
    const T& front() const {return read().front();}
    T& front() {return write().front();}
    const T& back() const {return read().back();}
    T& back() {return write().back();}
    const T* data() const noexcept {return read().data();}
    T* data() {return write().data();}
    const_iterator begin() const noexcept {return read().begin();}
    const_iterator end() const noexcept {return read().end();}
    iterator begin() {return write().begin();}
    iterator end() {return write().end();}
    const_iterator cbegin() const noexcept {return read().cbegin();}
    const_iterator cend() const noexcept {return read().cend();}
    const_reverse_iterator rbegin() const noexcept {return read().rbegin();}
    const_reverse_iterator rend() const noexcept {return read().rend();}
    reverse_iterator rbegin() {return write().rbegin();}
    reverse_iterator rend() {return write().rend();}
    void clear() noexcept {values_.reset();}
    void reserve(size_type size) {write().reserve(size);}
    void resize(size_type size) {write().resize(size);}
    void resize(size_type size,const T& value) {write().resize(size,value);}
    void push_back(const T& value) {write().push_back(value);}
    void push_back(T&& value) {write().push_back(std::move(value));}
    template<class... Args> T& emplace_back(Args&&... args) {return write().emplace_back(std::forward<Args>(args)...);}
    void pop_back() {write().pop_back();}
    template<class... Args> void assign(Args&&... args) {write().assign(std::forward<Args>(args)...);}
    // Rebase a borrowed position before detachment changes the backing vector.
    template<class... Args> iterator insert(const_iterator at,Args&&... args) {
        const auto offset=at-read().begin();auto& values=write();
        return values.insert(values.cbegin()+offset,std::forward<Args>(args)...);
    }
    iterator erase(const_iterator at) {
        const auto offset=at-read().begin();auto& values=write();return values.erase(values.cbegin()+offset);
    }
    iterator erase(const_iterator first,const_iterator last) {
        const auto a=first-read().begin(),b=last-read().begin();auto& values=write();return values.erase(values.cbegin()+a,values.cbegin()+b);
    }
    void swap(SharedVector& other) noexcept {values_.swap(other.values_);}
    bool operator==(const SharedVector& other) const {return shares_storage(other) || read()==other.read();}
    bool operator==(const std::vector<T>& other) const {return read()==other;}
};
}
