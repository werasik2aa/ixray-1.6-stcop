////////////////////////////////////////////////////////////////////////////
//	Module 		: associative_vector.h
//	Created 	: 14.10.2005
//  Modified 	: 14.10.2005
//	Author		: Dmitriy Iassenev
//	Description : associative vector container
////////////////////////////////////////////////////////////////////////////

#pragma once

template <typename in_key_type, typename in_data_type, typename in_compare_predicate_type>
class associative_vector_compare_predicate :
    public in_compare_predicate_type
{
private:
    using inherited = in_compare_predicate_type;

public:
    using _key_type = in_key_type;
    using _data_type = in_data_type;
    using _compare_predicate_type = in_compare_predicate_type;

public:
    using value_type = std::pair<_key_type, _data_type>;

public:
    associative_vector_compare_predicate() = default;
    associative_vector_compare_predicate(const _compare_predicate_type& compare_predicate)
        : inherited(compare_predicate) {}

    bool operator()(const _key_type& lhs, const _key_type& rhs) const
    {
        return (inherited::operator()(lhs, rhs));
    }

    bool operator()(const value_type& lhs, const value_type& rhs) const
    {
        return (operator()(lhs.first, rhs.first));
    }

    bool operator()(const value_type& lhs, const _key_type& rhs) const
    {
        return (operator()(lhs.first, rhs));
    }

    bool operator()(const _key_type& lhs, const value_type& rhs) const
    {
        return (operator()(lhs, rhs.first));
    }
};

template <typename _key_type, typename _data_type, typename _compare_predicate_type = std::less<_key_type>>
class associative_vector :
    protected xr_vector<std::pair<_key_type, _data_type>>,
    protected associative_vector_compare_predicate<_key_type, _data_type, _compare_predicate_type>
{
private:
    using self_type = associative_vector<_key_type, _data_type, _compare_predicate_type>;
    using inherited = xr_vector<std::pair<_key_type,_data_type>>;

public:
    using value_compare = associative_vector_compare_predicate<_key_type, _data_type, _compare_predicate_type>;

    using allocator_type = typename inherited::allocator_type;
    using const_pointer = typename inherited::const_pointer;
    using const_reference = typename inherited::const_reference;
    using const_iterator = typename inherited::const_iterator;
    using const_reverse_iterator = typename inherited::const_reverse_iterator;
    using pointer = typename inherited::pointer;
    using reference = typename inherited::reference;
    using iterator = typename inherited::iterator;
    using reverse_iterator = typename inherited::reverse_iterator;
    using difference_type = typename allocator_type::difference_type;
    using key_compare = _compare_predicate_type;
    using key_type = _key_type;
    using mapped_type = _data_type;
    using size_type = typename inherited::size_type;
    using value_type = typename inherited::value_type;
    using insert_result = std::pair<iterator, bool>;
    using equal_range_result = std::pair<iterator, iterator>;
    using const_equal_range_result = std::pair<const_iterator, const_iterator>;

private:
    IC void actualize() const;

public:
    template <typename _iterator_type>
    IC associative_vector(_iterator_type first, _iterator_type last, const key_compare &predicate = key_compare(), const allocator_type &allocator = allocator_type());
    IC associative_vector(const key_compare &predicate = key_compare(), const allocator_type &allocator = allocator_type());
    IC explicit associative_vector(const key_compare &predicate);
    IC iterator begin();
    IC iterator end();
    IC reverse_iterator rbegin();
    IC iterator rend();
    IC insert_result insert(const value_type &value);
    IC iterator insert(iterator where, const value_type &value);
    template <class _iterator_type>
    IC void insert(_iterator_type first, _iterator_type last);
    IC void erase(iterator element);
    IC void erase(iterator first, iterator last);
    IC size_type erase(const key_type &key);
    IC void clear();
    IC iterator find(const key_type &key);
    IC iterator lower_bound(const key_type &key);
    IC iterator upper_bound(const key_type &key);
    IC equal_range_result equal_range(const key_type &key);
    IC void swap(self_type &object);

public:
    IC const_iterator begin() const;
    IC const_iterator end() const;
    IC const_reverse_iterator rbegin() const;
    IC const_reverse_iterator rend() const;
    IC const_iterator find(const key_type &key) const;
    IC const_iterator lower_bound(const key_type &key) const;
    IC const_iterator upper_bound(const key_type &key) const;
    IC const_equal_range_result equal_range(const key_type &key) const;
    IC size_type count(const key_type &key) const;
    IC size_type max_size() const;
    IC u32 size() const;
    IC bool empty() const;
    IC key_compare key_comp() const;
    IC value_compare value_comp() const;
    IC allocator_type get_allocator() const;

    IC const key_type& get_key_at(const size_t index) const
    {
        const inherited* obj_inherited = static_cast<const inherited*>(this);
        return (*obj_inherited)[index].first;
    }

    IC const mapped_type& get_value_at(const size_t index) const
    {
        const inherited* obj_inherited = static_cast<const inherited*>(this);
        return (*obj_inherited)[index].second;
    }

    IC mapped_type& get_value_at(const size_t index)
    {
        inherited* obj_inherited = static_cast<inherited*>(this);
        return (*obj_inherited)[index].second;
    }
public:
    IC mapped_type &operator[] (const key_type &key);
    IC self_type &operator= (const self_type &right);
    IC bool operator< (const self_type &right) const;
    IC bool operator<= (const self_type &right) const;
    IC bool operator> (const self_type &right) const;
    IC bool operator>= (const self_type &right) const;
    IC bool operator== (const self_type &right) const;
    IC bool operator!= (const self_type &right) const;
};

template <typename _key_type, typename _data_type, typename _compare_predicate_type>
IC void swap(associative_vector<_key_type, _data_type, _compare_predicate_type> &left, associative_vector<_key_type, _data_type, _compare_predicate_type> &right)
{
    left.swap(right);
}

////////////////////////////////////////////////////////////////////////////
//	Module 		: associative_vector.h
//	Created 	: 14.10.2005
//  Modified 	: 14.10.2005
//	Author		: Dmitriy Iassenev
//	Description : associative vector container inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION	\
    template <\
        typename _key_type,\
        typename _data_type,\
        typename _compare_predicate_type\
    >

#define _associative_vector	\
    associative_vector<\
        _key_type,\
        _data_type,\
        _compare_predicate_type\
    >

TEMPLATE_SPECIALIZATION
IC _associative_vector::associative_vector(const key_compare &predicate, const allocator_type &allocator_) :
    value_compare(predicate)
{
}

TEMPLATE_SPECIALIZATION
IC _associative_vector::associative_vector(const key_compare &predicate) :
    value_compare(predicate)
{
}

TEMPLATE_SPECIALIZATION
template <typename _iterator_type>
IC _associative_vector::associative_vector(_iterator_type first, _iterator_type last, const key_compare &predicate, const allocator_type &allocator) :
    inherited(first,last),
    value_compare(predicate)
{
    std::sort(begin(),end(),(value_compare&)(*this));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::begin()
{
    actualize();
    return (inherited::begin());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::end()
{
    actualize();
    return (inherited::end());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_iterator _associative_vector::begin() const
{
    actualize();
    return (inherited::begin());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_iterator _associative_vector::end() const
{
    actualize();
    return (inherited::end());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::reverse_iterator _associative_vector::rbegin()
{
    actualize();
    return (inherited::rbegin());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::rend()
{
    actualize();
    return (inherited::rend());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_reverse_iterator _associative_vector::rbegin() const
{
    actualize();
    return (inherited::rbegin());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_reverse_iterator _associative_vector::rend() const
{
    actualize();
    return (inherited::rend());
}

TEMPLATE_SPECIALIZATION
IC void _associative_vector::clear()
{
    inherited::clear();
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::size_type _associative_vector::max_size() const
{
    return (inherited::max_size());
}

TEMPLATE_SPECIALIZATION
IC u32 _associative_vector::size() const
{
    return ((u32)inherited::size());
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::empty() const
{
    return (inherited::empty());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::allocator_type _associative_vector::get_allocator() const
{
    return (inherited::get_allocator());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::mapped_type &_associative_vector::operator[] (const key_type &key)
{
    iterator I = find(key);
    if (I != end())
        return ((*I).second);

    return (insert(value_type(key,mapped_type())).first->second);
}

TEMPLATE_SPECIALIZATION
IC void _associative_vector::swap(self_type &right)
{
    inherited::swap(right);
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::key_compare _associative_vector::key_comp() const
{
    return (key_compare());
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::value_compare _associative_vector::value_comp() const
{
    return (value_compare(key_comp()));
}

TEMPLATE_SPECIALIZATION
IC void _associative_vector::erase(iterator element)
{
    inherited::erase(element);
}

TEMPLATE_SPECIALIZATION
IC void _associative_vector::erase(iterator first, iterator last)
{
    inherited::erase(first,last);
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::size_type _associative_vector::erase(const key_type &key)
{
    iterator I = find(key);
    if (I == end())
        return (0);

    erase(I);
    return (1);
}

TEMPLATE_SPECIALIZATION
IC void _associative_vector::actualize() const
{
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::lower_bound(const key_type &key)
{
    actualize();
    value_compare &self_ = *this;
    return (std::lower_bound(begin(),end(),key,self_));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_iterator _associative_vector::lower_bound(const key_type &key) const
{
    actualize();
    const value_compare &self_ = *this;
    return (std::lower_bound(begin(),end(),key,self_));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::upper_bound(const key_type &key)
{
    actualize();
    value_compare &self = *this;
    return (std::upper_bound(begin(),end(),key,self));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_iterator _associative_vector::upper_bound(const key_type &key) const
{
    actualize();
    const value_compare &self = *this;
    return (std::upper_bound(begin(),end(),key,self));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::insert_result _associative_vector::insert(const value_type &value)
{
    actualize();
    bool found = true;
    iterator I = lower_bound(value.first);
    if (I == end() || this->operator()(value.first,(*I).first)) {
        I = inherited::insert(I,value);
        found = false;
    }
    else
        *I = value;
    return (insert_result(I,!found));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::insert(iterator where, const value_type &value)
{
    if (
            (where != end()) &&
            (operator()(*where,value)) &&
            ((where - begin()) == size()) &&
            (!operator()(value,*(where + 1))) &&
            (operator()(*(where + 1),value))
        )
            return (inherited::insert(where,value));

    return (insert(value).first);
}

TEMPLATE_SPECIALIZATION
template <class _iterator_type>
IC void _associative_vector::insert(_iterator_type first, _iterator_type last)
{
    if ((last - first) < log2(size() + (last - first))) {
        for (; first != last; ++first)
            insert(*first);

        return;
    }

    inherited::insert(end(),first,last);
    std::sort(begin(),end(),(value_compare&)(*this));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::iterator _associative_vector::find(const key_type &key)
{
    actualize();
    iterator I = lower_bound(key);
    if (I == end())
        return (end());

    if (this->operator()(key,(*I).first))
        return (end());

    return (I);
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_iterator _associative_vector::find(const key_type &key) const
{
    actualize();
    const_iterator I = lower_bound(key);
    if (I == end())
        return (end());

    if (this->operator()(key,(*I).first))
        return (end());

    return (I);
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::size_type _associative_vector::count(const key_type &key) const
{
    actualize();
    return (find(key) == end() ? 0 : 1);
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::equal_range_result _associative_vector::equal_range(const key_type &key)
{
    actualize();
    iterator I = lower_bound(key);
    if (I == end())
        return (equal_range_result(end(),end()));

    if (operator()(key,(*I).first))
        return (equal_range_result(I,I));

    VERIFY(!operator()(key,(*I).first));
    return (equal_range_result(I,I+1));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::const_equal_range_result _associative_vector::equal_range(const key_type &key) const
{
    actualize();
    const_iterator I = lower_bound(key);
    if (I == end())
        return (const_equal_range_result(end(),end()));

    if (operator()(key,(*I).first))
        return (const_equal_range_result(I,I));

    VERIFY(!operator()(key,(*I).first));
    return (const_equal_range_result(I,I+1));
}

TEMPLATE_SPECIALIZATION
IC typename _associative_vector::self_type &_associative_vector::operator= (const self_type &right)
{
    (inherited&)(*this) = right;
    return (*this);
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::operator< (const self_type &right) const
{
    return (((const inherited &)(*this)) < right);
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::operator<= (const self_type &right) const
{
    return !(right < ((const inherited&)(*this)));
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::operator> (const self_type &right) const
{
    return (right < ((const inherited&)(*this)));
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::operator>= (const self_type &right) const
{
    return !(((const inherited&)(*this)) < right);
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::operator== (const self_type &right) const
{
    return (((const inherited &)(*this)) == right);
}

TEMPLATE_SPECIALIZATION
IC bool _associative_vector::operator!= (const self_type &right) const
{
    return !(((const inherited&)(*this)) == right);
}

#undef TEMPLATE_SPECIALIZATION
#undef _associative_vector
