// SPDX-License-Identifier: LGPL-3.0-or-later
#include "hyperlink_internal.h"
#include <algorithm>
namespace turjan {
namespace {
void boundary(const Paragraph& p,std::size_t at) {
    if(at>p.text.size() || (at<p.text.size() && (static_cast<unsigned char>(p.text[at])&0xc0)==0x80))
        throw std::invalid_argument("Hyperlink endpoint splits UTF-8");
}
void label(const std::string& value,bool target) {
    if((target && (value.empty() || value=="#")) || value.size()>32768 ||
       std::any_of(value.begin(),value.end(),[](unsigned char c) { return c<32 || c==127; }))
        throw std::invalid_argument("Invalid hyperlink target or tooltip");
    (void)grapheme_boundaries(value);
}
void append(std::vector<HyperlinkSpan>& out,HyperlinkSpan span) {
    if(span.first>=span.last) return;
    if(!out.empty() && out.back().last==span.first && out.back().target==span.target && out.back().tooltip==span.tooltip)
        out.back().last=span.last;
    else out.push_back(std::move(span));
}
}
const HyperlinkSpan* hyperlink_at(const Paragraph& p,std::size_t offset) {
    if(offset>p.text.size()) throw std::out_of_range("Hyperlink query exceeds paragraph");
    for(const auto& link:p.hyperlinks) if(offset>=link.first && offset<link.last) return &link;
    return nullptr;
}
// External/checkpoint inputs must already be canonical, not repaired silently.
void validate_hyperlink_spans(const Paragraph& p) {
    const HyperlinkSpan* previous=nullptr;
    for(const auto& link:p.hyperlinks) {
        boundary(p,link.first);boundary(p,link.last);label(link.target,true);label(link.tooltip,false);
        if(link.first>=link.last || (previous && (link.first<previous->last ||
            (link.first==previous->last && link.target==previous->target && link.tooltip==previous->tooltip))))
            throw std::invalid_argument("Noncanonical hyperlink spans");
        previous=&link;
    }
}
namespace detail {
std::vector<HyperlinkSpan> compact_hyperlinks(const std::vector<HyperlinkSpan>& source) {
    std::vector<HyperlinkSpan> out;
    for(auto link:source) append(out,std::move(link));
    return out;
}
// Slices retain link targets but receive coordinates relative to their new text.
std::vector<HyperlinkSpan> slice_hyperlinks(const Paragraph& p,std::size_t first,std::size_t last) {
    std::vector<HyperlinkSpan> out;
    for(auto link:p.hyperlinks) {
        link.first=std::max(link.first,first);link.last=std::min(link.last,last);
        if(link.first>=link.last) continue;
        link.first-=first;link.last-=first;append(out,std::move(link));
    }
    return out;
}
// Typing strictly inside a link extends it; typing at either edge stays outside.
std::vector<HyperlinkSpan> insert_hyperlinks(const Paragraph& p,std::size_t at,std::size_t count) {
    auto out=p.hyperlinks;
    for(auto& link:out) {
        if(at<=link.first) {link.first+=count;link.last+=count;}
        else if(at<link.last) link.last+=count;
    }
    return out;
}
std::vector<HyperlinkSpan> erase_hyperlinks(const Paragraph& p,std::size_t first,std::size_t last) {
    auto out=slice_hyperlinks(p,0,first);
    for(auto link:slice_hyperlinks(p,last,p.text.size())) {link.first+=first;link.last+=first;append(out,std::move(link));}
    return out;
}
std::vector<HyperlinkSpan> join_hyperlinks(const Paragraph& a,const Paragraph& b) {
    auto out=a.hyperlinks;
    for(auto link:b.hyperlinks) {link.first+=a.text.size();link.last+=a.text.size();append(out,std::move(link));}
    return out;
}
}
// Metadata changes share the existing private draft and atomic history boundary.
void Edit::set_hyperlink(ParagraphId id,std::size_t first,std::size_t last,std::string target,std::string tooltip) {
    const auto i=index(id);const auto& source=*draft_.paragraphs[i];boundary(source,first);boundary(source,last);
    if(first>last) throw std::invalid_argument("Reversed hyperlink range");
    if(!target.empty()) label(target,true);label(tooltip,false);
    if(first==last) return;
    auto links=detail::slice_hyperlinks(source,0,first);
    if(!target.empty()) append(links,{first,last,std::move(target),std::move(tooltip)});
    for(auto link:detail::slice_hyperlinks(source,last,source.text.size())) {link.first+=last;link.last+=last;append(links,std::move(link));}
    if(links==source.hyperlinks) return;
    auto p=std::make_shared<Paragraph>(source);p->hyperlinks=std::move(links);validate_hyperlink_spans(*p);
    draft_.paragraphs[i]=std::move(p);changed_=true;
}
}
