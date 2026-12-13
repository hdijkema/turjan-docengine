// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "miniz.h"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <sstream>

namespace turjan {
DocxUnsupported::DocxUnsupported(std::vector<DocxIssue> issues)
    : std::runtime_error("Unsupported DOCX feature: " +
                         (issues.empty() ? std::string("unknown")
                                         : issues.front().code + " (" + issues.front().part +
                                               "): " + issues.front().detail)),
      issues_(std::move(issues)) {}
} // namespace turjan
namespace turjan::docx {
void Context::check() const {
    if (stop.stop_requested())
        throw DocxCancelled();
}
// Retain a bounded, deduplicated coverage report; no partially accepted file
// escapes by default when a functional source feature cannot be represented.
void Context::issue(std::string code, std::string source, std::string detail, DocxIssueKind kind) {
    check();
    if (std::none_of(issues.begin(), issues.end(), [&](const auto &issue) {
            return issue.code == code && issue.part == source && issue.detail == detail;
        })) {
        if (issues.size() >= 256)
            throw std::invalid_argument("DOCX coverage report exceeds limit");
        issues.push_back({kind, std::move(code), std::move(source), std::move(detail)});
    }
}
void Context::finish() const {
    check();
    if (!options.allow_unsupported && std::any_of(issues.begin(), issues.end(), [](const auto &issue) {
            return issue.kind == DocxIssueKind::unsupported;
        })) {
        auto report = issues;
        std::stable_sort(report.begin(), report.end(),
                         [](const auto &a, const auto &b) { return a.kind > b.kind; });
        throw DocxUnsupported(std::move(report));
    }
}
std::string local(std::string_view name) {
    const auto colon = name.find(':');
    return std::string(name.substr(colon == name.npos ? 0 : colon + 1));
}
// Resolve actual namespace bindings, including arbitrary/default Word prefixes.
// Attributes never inherit an element's default namespace.
std::string uri(Node node, std::string_view qualified, bool attribute) {
    const auto colon = qualified.find(':');
    // XML reserves this prefix even when no xmlns:xml attribute is present.
    if(colon!=qualified.npos && qualified.substr(0,colon)=="xml")
        return "http://www.w3.org/XML/1998/namespace";
    if (colon == qualified.npos && attribute)
        return {};
    const auto declaration =
        colon == qualified.npos ? std::string("xmlns") : "xmlns:" + std::string(qualified.substr(0, colon));
    for (auto at = node; at; at = at.parent())
        if (auto a = at.attribute(declaration.c_str()))
            return a.value();
    return {};
}
bool is_word(Node node, std::string_view name) {
    const auto ns = uri(node, node.name());
    return node.type() == pugi::node_element && local(node.name()) == name &&
           (ns == word || ns == strict_word);
}
Node child(Node node, std::string_view name) {
    for (auto n : node.children())
        if (is_word(n, name))
            return n;
    return {};
}
std::string attr(Node node, std::string_view name, std::string fallback) {
    for (auto a : node.attributes())
        if (local(a.name()) == name) {
            const auto ns = uri(node, a.name(), true);
            if (ns == word || ns == strict_word)
                return a.value();
        }
    return fallback;
}
std::int32_t number(std::string_view value) {
    std::int32_t result = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
        throw std::invalid_argument("Invalid DOCX integer: " + std::string(value));
    return result;
}
std::int32_t integer(Node node, std::string_view name, std::int32_t fallback) {
    const auto v = attr(node, name);
    return v.empty() ? fallback : number(v);
}
bool on(Node node) {
    const auto v = attr(node, "val", "true");
    if (v == "0" || v == "false" || v == "off")
        return false;
    if (v == "1" || v == "true" || v == "on")
        return true;
    throw std::invalid_argument("Invalid DOCX boolean");
}
// Unknown functional property elements are reported, not silently discarded.
void known(Node node, std::string_view names, Context &context, std::string_view source) {
    const auto accepted = " " + std::string(names) + " ";
    for (auto n : node.children())
        if (n.type() == pugi::node_element) {
            const auto key = local(n.name());
            const bool ligatures=key=="ligatures" && uri(n,n.name())==word2010 && accepted.find(" w14:ligatures ")!=std::string::npos;
            if (!ligatures && (!is_word(n, key) || accepted.find(" " + key + " ") == std::string::npos))
                context.issue("unsupported-property", std::string(source), n.name());
        }
}
Node add(Node node, const char *name) {
    return node.append_child(("w:" + std::string(name)).c_str());
}
void set(Node node, const char *name, std::string_view v) {
    node.append_attribute(("w:" + std::string(name)).c_str()).set_value(std::string(v).c_str());
}
void set(Node node, const char *name, std::int64_t v) {
    set(node, name, std::to_string(v));
}
void value(Node node, const char *name, std::string_view v) {
    set(add(node, name), "val", v);
}
void value(Node node, const char *name, std::int64_t v) {
    set(add(node, name), "val", v);
}
// Parse without DTD/entity resolution and cap node/depth work before conversion.
pugi::xml_document xml(std::span<const std::uint8_t> data) {
    if (data.empty() || data.size() > maximum_bytes)
        throw std::invalid_argument("Invalid DOCX XML size");
    pugi::xml_document result;
    const auto parsed = result.load_buffer(data.data(), data.size(), pugi::parse_full | pugi::parse_ws_pcdata,
                                           pugi::encoding_auto);
    if (!parsed)
        throw std::invalid_argument(std::string("Malformed DOCX XML: ") + parsed.description());
    std::vector<std::pair<Node, std::size_t>> pending{{result, 0}};
    std::size_t count = 0;
    while (!pending.empty()) {
        const auto [node, depth] = pending.back();
        pending.pop_back();
        // Explicit canonical formatting can exceed one million nodes in a
        // bounded large document; keep a finite cap that admits our own export.
        if (++count > 2000000 || depth > 128 || node.type() == pugi::node_doctype)
            throw std::invalid_argument("DOCX XML depth/nodes/DTD outside profile");
        for (auto n : node.children())
            pending.push_back({n, depth + 1});
    }
    return result;
}
std::vector<std::uint8_t> xml_bytes(const pugi::xml_document &document) {
    std::ostringstream stream;
    document.save(stream, "", pugi::format_raw, pugi::encoding_utf8);
    const auto text = stream.str();
    return {text.begin(), text.end()};
}
namespace {
// OPC targets are package paths, never filesystem/network requests. Normalize
// escaped UTF-8 bytes and relative components without allowing a root escape.
std::string target(std::string_view source, std::string_view name) {
    std::string decoded;
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '%') {
            if (i + 2 >= name.size())
                throw std::invalid_argument("Invalid OPC percent escape");
            unsigned byte = 0;
            const auto p = std::from_chars(name.data() + i + 1, name.data() + i + 3, byte, 16);
            if (p.ec != std::errc{} || p.ptr != name.data() + i + 3 || byte == 0 || byte == '/' ||
                byte == '\\')
                throw std::invalid_argument("Invalid OPC path escape");
            decoded += static_cast<char>(byte);
            i += 2;
        } else
            decoded += name[i];
    }
    if (decoded.empty() || decoded.find_first_of("\\:#?\0", 0, 5) != std::string::npos)
        throw std::invalid_argument("Invalid OPC target");
    std::string path;
    if (decoded.front() != '/') {
        const auto slash = source.rfind('/');
        if (slash != source.npos)
            path = std::string(source.substr(0, slash + 1));
    }
    path += decoded;
    std::vector<std::string> components;
    std::size_t begin = 0;
    while (begin <= path.size()) {
        const auto end = path.find('/', begin);
        const auto part = path.substr(begin, end == path.npos ? path.npos : end - begin);
        if (part == "..") {
            if (components.empty())
                throw std::invalid_argument("OPC target escapes package");
            components.pop_back();
        } else if (!part.empty() && part != ".")
            components.push_back(part);
        if (end == path.npos)
            break;
        begin = end + 1;
    }
    std::string result;
    for (const auto &part : components) {
        if (!result.empty())
            result += '/';
        result += part;
    }
    return result;
}
} // namespace
// Decode an entire bounded archive privately. No extraction to disk, implicit
// relationship fetching, password handling or macro execution exists here.
Package unpack(std::span<const std::uint8_t> bytes, Context &context) {
    context.check();
    if (bytes.empty() || bytes.size() > maximum_bytes)
        throw std::invalid_argument("DOCX archive exceeds 64 MiB or is empty");
    struct Archive {
        mz_zip_archive zip{};
        ~Archive() {
            mz_zip_reader_end(&zip);
        }
    } archive;
    if (!mz_zip_reader_init_mem(&archive.zip, bytes.data(), bytes.size(), 0))
        throw std::invalid_argument("Invalid/encrypted DOCX ZIP package");
    const auto count = mz_zip_reader_get_num_files(&archive.zip);
    if (count > 4096)
        throw std::invalid_argument("Too many DOCX package parts");
    Package result;
    std::set<std::string> folded;
    std::uint64_t total = 0;
    for (mz_uint index = 0; index < count; ++index) {
        context.check();
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&archive.zip, index, &stat) || stat.m_is_encrypted ||
            !stat.m_is_supported)
            throw std::invalid_argument("Unsupported/encrypted ZIP entry");
        const auto length = mz_zip_reader_get_filename(&archive.zip, index, nullptr, 0);
        if (!length || length > 1024)
            throw std::invalid_argument("Invalid OPC part name length");
        std::string name(length, '\0');
        mz_zip_reader_get_filename(&archive.zip, index, name.data(), length);
        name.pop_back();
        if (name.find('\0') != name.npos || name.empty() || name.front() == '/' ||
            name.find('\\') != name.npos)
            throw std::invalid_argument("Unsafe OPC part name");
        for (std::size_t p = 0; p < name.size();) {
            const auto end = name.find('/', p);
            if (name.substr(p, end == name.npos ? name.npos : end - p) == "..")
                throw std::invalid_argument("Unsafe ZIP traversal");
            if (end == name.npos)
                break;
            p = end + 1;
        }
        if (stat.m_is_directory)
            continue;
        name = target({}, "/" + name);
        auto key = name;
        for (auto &c : key)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        if (!folded.insert(key).second)
            throw std::invalid_argument("Duplicate/ambiguous OPC part name");
        if (key.ends_with("vbaproject.bin"))
            throw std::invalid_argument("Macro-bearing DOCX is outside this profile");
        if (stat.m_uncomp_size > maximum_bytes || (total += stat.m_uncomp_size) > maximum_bytes)
            throw std::invalid_argument("Expanded DOCX exceeds 64 MiB");
        std::vector<std::uint8_t> data(static_cast<std::size_t>(stat.m_uncomp_size));
        if (!mz_zip_reader_extract_to_mem(&archive.zip, index, data.data(), data.size(), 0))
            throw std::invalid_argument("DOCX ZIP decompression/CRC failed");
        result.emplace(std::move(name), std::move(data));
    }
    return result;
}
// Emit sorted parts with miniz's time-free memory writer. Consumers own the
// destination path and atomic replacement policy; source snapshots are untouched.
std::vector<std::uint8_t> pack(const Package &parts, Context &context) {
    struct Archive {
        mz_zip_archive zip{};
        ~Archive() {
            mz_zip_writer_end(&zip);
        }
    } archive;
    if (!mz_zip_writer_init_heap(&archive.zip, 0, 0))
        throw std::runtime_error("Cannot create DOCX ZIP");
    std::size_t total = 0;
    for (const auto &[name, data] : parts) {
        context.check();
        if (data.size() > maximum_bytes || total > maximum_bytes - data.size())
            throw std::invalid_argument("DOCX output exceeds 64 MiB");
        total += data.size();
        if (!mz_zip_writer_add_mem(&archive.zip, name.c_str(), data.data(), data.size(), MZ_DEFAULT_LEVEL))
            throw std::runtime_error("Cannot write DOCX package part");
    }
    void *memory = nullptr;
    std::size_t size = 0;
    if (!mz_zip_writer_finalize_heap_archive(&archive.zip, &memory, &size))
        throw std::runtime_error("Cannot finalize DOCX ZIP");
    std::unique_ptr<void, decltype(&mz_free)> owned(memory, &mz_free);
    const auto *start = static_cast<const std::uint8_t *>(memory);
    return {start, start + size};
}
std::string related(const Package &parts, std::string_view source, std::string_view role,std::string_view identity) {
    const auto slash = source.rfind('/');
    const auto name =
        source.empty()
            ? std::string("_rels/.rels")
            : (slash == source.npos ? std::string{} : std::string(source.substr(0, slash + 1))) + "_rels/" +
                  std::string(source.substr(slash == source.npos ? 0 : slash + 1)) + ".rels";
    const auto at = parts.find(name);
    if (at == parts.end())
        return {};
    const auto doc = xml(at->second);
    const auto root = doc.document_element();
    if (local(root.name()) != "Relationships" || uri(root, root.name()) != rels)
        throw std::invalid_argument("Invalid OPC relationships root");
    std::string result;
    std::set<std::string> identities;
    for (auto node : root.children())
        if (node.type() == pugi::node_element) {
            if(local(node.name())!="Relationship" || uri(node,node.name())!=rels ||
               std::string_view(node.attribute("Id").value()).empty() || !identities.insert(node.attribute("Id").value()).second)
                throw std::invalid_argument("Invalid/duplicate OPC relationship identity");
            if(!identity.empty() && identity!=node.attribute("Id").value()) continue;
            const auto type = std::string(node.attribute("Type").value());
            if (type != "http://schemas.openxmlformats.org/officeDocument/2006/relationships/" +
                            std::string(role) &&
                type != "http://purl.oclc.org/ooxml/officeDocument/relationships/" + std::string(role))
                continue;
            if (std::string_view(node.attribute("TargetMode").value()) == "External")
                throw std::invalid_argument("External core DOCX relationship is not allowed");
            if (!result.empty())
                throw std::invalid_argument("Duplicate DOCX core relationship");
            result = target(source, node.attribute("Target").value());
            if (!parts.contains(result))
                throw std::invalid_argument("Missing DOCX relationship target: " + result);
        }
    return result;
}
// Hyperlink Targets stay URI strings. In contrast with related(), no target
// normalization, package lookup, filesystem access or network request is performed.
std::string external_relationship(const Package& parts,std::string_view source,std::string_view id,std::string_view role) {
    const auto slash=source.rfind('/');
    const auto name=(slash==source.npos ? std::string{} : std::string(source.substr(0,slash+1)))+"_rels/"+
        std::string(source.substr(slash==source.npos ? 0 : slash+1))+".rels";
    const auto at=parts.find(name);if(at==parts.end()) throw std::invalid_argument("Missing hyperlink relationships part");
    const auto doc=xml(at->second);const auto root=doc.document_element();
    if(local(root.name())!="Relationships" || uri(root,root.name())!=rels) throw std::invalid_argument("Invalid hyperlink relationships root");
    std::string target;bool found=false;
    for(auto node:root.children()) if(node.type()==pugi::node_element && local(node.name())=="Relationship" && uri(node,node.name())==rels && std::string_view(node.attribute("Id").value())==id) {
        if(found) throw std::invalid_argument("Duplicate hyperlink relationship identity");found=true;
        const std::string_view type=node.attribute("Type").value();
        if((type!=std::string("http://schemas.openxmlformats.org/officeDocument/2006/relationships/")+std::string(role) &&
            type!=std::string("http://purl.oclc.org/ooxml/officeDocument/relationships/")+std::string(role)) ||
            std::string_view(node.attribute("TargetMode").value())!="External")
            throw std::invalid_argument("Expected external relationship role");
        target=node.attribute("Target").value();
    }
    if(!found || target.empty()) throw std::invalid_argument("Missing hyperlink relationship target");
    return target;
}
// Preserve the established hyperlink API; image links share inert role validation.
std::string external_hyperlink(const Package& parts,std::string_view source,std::string_view id) {
    return external_relationship(parts,source,id,"hyperlink");
}
} // namespace turjan::docx
