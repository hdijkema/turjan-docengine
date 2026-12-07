// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
#include <stop_token>

namespace turjan {
enum class DocxIssueKind { information, unsupported };
struct DocxIssue {
    DocxIssueKind kind;
    std::string code, part, detail;
};
struct DocxOptions {
    // Explicit opt-in only: unsupported source features may be omitted/normalized.
    // Every such omission remains in the returned report. Default rejects them.
    bool allow_unsupported = false;
    // Import only. Zero keeps standalone numbering (first body paragraph ID 1, other
    // IDs from 2). A nonzero value (>= 2) allocates every identity from it, so the
    // result can replace a live document: pass Document::checkpoint().next_id.
    std::uint64_t first_id = 0;
};
class DocxUnsupported : public std::runtime_error {
  public:
    explicit DocxUnsupported(std::vector<DocxIssue> issues);
    const std::vector<DocxIssue> &issues() const noexcept {
        return issues_;
    }

  private:
    std::vector<DocxIssue> issues_;
};
class DocxCancelled : public std::runtime_error {
  public:
    DocxCancelled() : std::runtime_error("DOCX operation cancelled") {}
};
struct DocxImportResult {
    DocumentCheckpoint checkpoint;
    std::vector<DocxIssue> issues;
};
struct DocxExportResult {
    std::vector<std::uint8_t> bytes;
    std::vector<DocxIssue> issues;
};
// goal: Import a bounded OOXML package into a new validated canonical checkpoint.
// pre: Owned/borrowed bytes remain valid for the call; no GUI or OS resources.
// post: The bytes and every live Document are unchanged; no file, network or OS
//       resource is touched, and nothing is published unless the whole package validates.
// result: Independent immutable UTF-8 model with fresh IDs, ready for Document().
//         Malformed/encrypted/macro packages throw invalid_argument; unsupported
//         functional features throw DocxUnsupported unless explicitly allowed.
// internals: Bounded miniz memory archive + namespace-aware pugixml traversal,
//            style/paragraph/table conversion and normal Document validation.
//            Cancellation throws DocxCancelled; no live document is changed.
DocxImportResult import_docx(std::span<const std::uint8_t> bytes, const DocxOptions &options = {},
                             std::stop_token stop = {});
// goal: Export a snapshot as an independent WordprocessingML DOCX byte package.
// pre: Valid immutable state; caller owns file/overwrite/atomic-save policy.
// post: The snapshot is unchanged and no file is written; when an unsupported
//       feature rejects the export, no bytes are returned.
// result: ZIP/XML bytes and explicit coverage/normalization notices. Unsupported
//         features reject by default before any bytes are returned. No source edit.
// internals: Shared property mappings + ordered body/nested-table XML, OPC parts,
//            relationships and deterministic in-memory ZIP construction.
DocxExportResult export_docx(Snapshot state, const DocxOptions &options = {}, std::stop_token stop = {});
} // namespace turjan
