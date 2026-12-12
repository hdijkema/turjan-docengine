// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <unordered_map>
#include "turjan/docx.h"
#include "pugixml.hpp"
#include <map>
#include <set>

namespace turjan::docx {
inline constexpr const char *word = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
inline constexpr const char *strict_word = "http://purl.oclc.org/ooxml/wordprocessingml/main";
inline constexpr const char *word2010 = "http://schemas.microsoft.com/office/word/2010/wordml";
inline constexpr const char *rels = "http://schemas.openxmlformats.org/package/2006/relationships";
inline constexpr std::size_t maximum_bytes = 64 * 1024 * 1024;
using Node = pugi::xml_node;
using Package = std::map<std::string, std::vector<std::uint8_t>>;
struct Context {
    DocxOptions options;
    std::stop_token stop;
    std::vector<DocxIssue> issues;
    std::string part = "word/document.xml";
    std::map<std::string, std::string> theme_fonts;
    std::map<std::string,std::uint32_t> theme_colors;
    bool table_context=false;
    void check() const;
    void issue(std::string code, std::string part, std::string detail,
               DocxIssueKind kind = DocxIssueKind::unsupported);
    void finish() const;
};
std::string local(std::string_view name);
std::string uri(Node node, std::string_view qualified, bool attribute = false);
bool is_word(Node node, std::string_view name);
Node child(Node node, std::string_view name);
std::string attr(Node node, std::string_view name, std::string fallback = {});
std::int32_t number(std::string_view value);
std::int32_t integer(Node node, std::string_view name, std::int32_t fallback = 0);
bool on(Node node);
// Equal-width section columns; unequal explicit widths remain a coverage issue.
TextColumns read_columns(Node section,Context& context);
void write_columns(Node section,const TextColumns& columns);
void known(Node node, std::string_view names, Context &context, std::string_view part);
Node add(Node node, const char *name);
void set(Node node, const char *name, std::string_view value);
void set(Node node, const char *name, std::int64_t value);
void value(Node parent, const char *name, std::string_view v);
void value(Node parent, const char *name, std::int64_t v);
pugi::xml_document xml(std::span<const std::uint8_t> data);
std::vector<std::uint8_t> xml_bytes(const pugi::xml_document &document);
Package unpack(std::span<const std::uint8_t> bytes, Context &context);
std::vector<std::uint8_t> pack(const Package &parts, Context &context);
std::string related(const Package &parts, std::string_view source, std::string_view role,std::string_view identity={});
// Resolve only an external hyperlink relationship as opaque UTF-8 data; no fetch.
std::string external_relationship(const Package&,std::string_view source,std::string_view id,std::string_view role);
std::string external_hyperlink(const Package&,std::string_view source,std::string_view id);
std::shared_ptr<const ImageData> jpeg_pixels(std::span<const std::uint8_t> bytes);
CharacterFormatPatch read_character(Node node, const CharacterStyle &base, bool toggle, Context &context);
ParagraphLayoutPatch read_layout(Node node, const ParagraphLayout &base, Context &context);
void write_character(Node node, const CharacterFormatPatch &patch, const CharacterStyle &base, bool toggle,
                     Context &context);
void write_layout(Node node, const ParagraphLayoutPatch &patch,
                  const std::vector<Twips> &inherited_tabs = {},const std::vector<AlignedTab>& inherited_aligned = {});
ParagraphLayout apply_layout(ParagraphLayout layout, const ParagraphLayoutPatch &patch);
ParagraphLayoutPatch layout_patch(const ParagraphLayout &layout);
CharacterFormatPatch difference(const CharacterStyle &style, const CharacterStyle &base);
std::uint32_t read_color(std::string_view text);
// Theme resolution is not implemented. Report preservation only for actual RGB;
// an automatic/missing fallback remains unsupported even with explicit opt-in.
std::uint32_t read_theme_color(Node node, const char* value, const char* theme,
                               const char* code, Context& context);
std::string write_color(std::uint32_t color);
// Resolve a DrawingML solid fill through package theme RGB and bounded HSL
// luminance transforms; unsupported colors/transforms remain explicit issues.
std::uint32_t read_drawing_color(Node fill,Context&);

// One private import owns source nodes and a complete unpublished graph. Node
// handles never escape its XML documents; all published text/properties are values.
struct Reader {
    void read_font_alternates();
    Context context;
    Package parts;
    std::size_t decoded_image_bytes=0; // Aggregate unique package-resource RGBA bytes.
    std::map<std::string,std::shared_ptr<const ImageData>> decoded_images;
    DocumentState state{};
    ObjectId next = 2;
    ObjectId first = 2; // Lowest allocated identity; the ID budget counts from here.
    bool fixed_root = true; // Standalone imports number the first body paragraph 1.
    bool root_paragraph = false;
    int compatibility_mode = 12; // OOXML default; our table measurement profile is 15.
    ParagraphStyle defaults;
    pugi::xml_document styles;
    std::map<std::string, Node> style_nodes;
    std::map<std::string, StyleId> style_ids;
    std::set<std::string> active_styles;
    std::string default_style;
    std::string main_part, styles_part;
    pugi::xml_document numbering_xml;
    std::map<std::string,Node> numbering_instances,numbering_abstract;
    std::map<std::string,ObjectId> numbering_ids;
    bool numbering_loaded=false;
    pugi::xml_document note_xml[2];
    std::string note_parts[2];
    std::map<std::pair<bool,std::int32_t>,Node> note_sources;
    std::set<std::pair<bool,std::int32_t>> used_notes;
    std::set<std::int32_t> note_template_ids[2],note_separator_ids[2];
    struct PendingNote {ObjectId object;bool endnote;std::int32_t source;};
    std::vector<PendingNote> pending_notes;
    ObjectId active_note=0;
    bool marker_seen=false;
    std::optional<CharacterStyle> table_character;
    struct BookmarkSource {
        std::string name;
        Anchor first, last;
        bool ended = false;
    };
    std::map<std::string, BookmarkSource> bookmarks;
    ObjectId id();
    void read_settings();
    void note_properties(Node parent,std::string_view part);
    void read_notes();
    void read_note_bodies();
    bool note_reference(Node node,Position at,StoryId owner);
    void read_styles();
    ObjectId numbering(Node properties,ParagraphStyle& style);
    StyleId style(std::string key);
    CharacterStyle run_format(Node properties, CharacterStyle format);
    CharacterStyle character_style(const std::string &key, CharacterStyle format, std::size_t depth);
    void story(Node source, StoryId owner, std::size_t depth = 0, Twips available = 0);
    void paragraph(Node source, StoryId owner);
    ObjectId table(Node source, Twips available, std::size_t depth);
    void page(Node source);
    void read_header(Node section);
    SectionProperties section(Node source);
    void finish_sections(Node body);
    SectionProperties previous_section;
    std::map<std::string,StoryId> footer_parts;
    std::map<std::string,StoryId> header_parts;
    bool sectioned=false;
    StoryId page_part(Node reference,const char* role);
    struct IndexSource {std::string instruction;Position first;StoryId story;};
    std::optional<IndexSource> pending_index;
    std::map<FieldId,std::string> field_targets;
    void begin_index(std::string instruction,Position first,StoryId owner);
    void end_index(Position last,StoryId owner);
    bool picture(Node drawing,Position at);
    bool text_frame(Node drawing,Position at);
    bool legacy_frame(Node pict,Position at);
    void math(Node source,Position at,CharacterStyle& format);
    void read_frames(ParagraphId anchor);
    struct PendingFrame {ObjectId object;Node content;};
    std::vector<PendingFrame> pending_frames;
};
// Typed local controls reuse ordinary cell stories or inline field source slots.
ContentControl read_control(Node source,Context& context);
Node write_control(Node parent,const ContentControl& control);
struct CellSource {Node node;std::optional<ContentControl> control;};
std::vector<CellSource> row_cells(Node row,Context& context);
// Borrow style layers in Word precedence order for this concrete cell extent.
std::vector<Node> table_style_layers(const std::vector<Node>& styles,const Table& table,
                                    std::size_t row,std::size_t column,std::size_t span);
void table_condition(Node properties,Context& context);
std::string page_reference_target(std::string_view instruction,Context& context);
// Snapshot-backed exporter owns only generated XML/report state. Existing source
// IDs resolve relationships; no mutation or pointer into temporary XML is retained.
struct Writer {
    void write_font_alternates(Package&);
    Context context;
    Snapshot state;
    std::map<std::string,std::map<std::string,std::string>> hyperlink_ids; // Part -> target -> rId.
    std::map<ObjectId,std::int32_t> note_ids;
    std::set<ObjectId> note_anchors;
    std::map<std::string,std::map<ObjectId,std::string>> image_ids;
    std::unordered_map<BookmarkId,std::size_t> bookmark_positions;
    std::unordered_map<ParagraphId,std::vector<std::size_t>> paragraph_bookmarks;
    std::unordered_map<ParagraphId,std::vector<const AnchoredObject*>> paragraph_objects;
    std::set<BookmarkId> generated_anchors;
    void prepare_positions(); // One immutable export graph; source IDs and order remain authoritative.
    void picture(Node run,const AnchoredObject& object);
    void section(Node parent,const SectionProperties& value);
    void write_page_parts(Package& parts);
    void text_frame(Node parent,const AnchoredObject& object);
    void math(Node parent,const AnchoredObject& object,const CharacterStyle& format);
    void write_images(Package& parts);
    void prepare_notes();
    void write_notes(Package& parts);
    void story(Node parent, StoryId owner, Twips available, std::size_t depth = 0);
    void paragraph(Node parent, const Paragraph &paragraph);
    void index_boundary(Node parent,Position at);
    void table(Node parent, const Table &table, Twips available, std::size_t depth);
    pugi::xml_document styles();
    pugi::xml_document numbering();
    void note_properties(Node settings);
    std::string style_key(StyleId id) const;
};
} // namespace turjan::docx
