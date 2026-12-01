/*
 * Example anybind binding for RE2 (regular expressions with linear-time matching).
 * SPDX-License-Identifier: MIT
 */
#include <anybind/anybind.h>
#include <re2/re2.h>
#include <re2/set.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Options = RE2::Options;

/* Result of a global replace: the new text and how many matches were replaced. */
struct ReplaceResult {
  std::string text;
  int count;
};

/* Every group of the first match in text[start, end), with unmatched groups empty. */
std::optional<std::vector<std::optional<std::string>>> match(const RE2& re, std::string_view text,
                                                             size_t start,
                                                             std::optional<size_t> end,
                                                             RE2::Anchor anchor) {
  const size_t stop = end.value_or(text.size());
  if (start > stop || stop > text.size()) throw std::out_of_range("match: bad start or end");
  std::vector<std::string_view> groups(static_cast<size_t>(re.NumberOfCapturingGroups()) + 1);
  if (!re.Match(text, start, stop, anchor, groups.data(), static_cast<int>(groups.size())))
    return std::nullopt;
  std::vector<std::optional<std::string>> out;
  out.reserve(groups.size());
  for (auto group : groups) {
    out.push_back(group.data() ? std::optional<std::string>(group) : std::nullopt);
  }
  return out;
}

}  // namespace

ANYBIND_STRUCT(ReplaceResult, text, count);

ANYBIND_MODULE(re2, m) {
  using namespace anybind::literals;
  using anybind::doc;
  using policy = anybind::return_value_policy;

  anybind::enum_<RE2::Anchor>(m, "Anchor")
      .value("UNANCHORED", RE2::UNANCHORED)
      .value("ANCHOR_START", RE2::ANCHOR_START)
      .value("ANCHOR_BOTH", RE2::ANCHOR_BOTH);

  anybind::enum_<RE2::ErrorCode>(m, "ErrorCode")
      .value("NoError", RE2::NoError)
      .value("ErrorInternal", RE2::ErrorInternal)
      .value("ErrorBadEscape", RE2::ErrorBadEscape)
      .value("ErrorBadCharClass", RE2::ErrorBadCharClass)
      .value("ErrorBadCharRange", RE2::ErrorBadCharRange)
      .value("ErrorMissingBracket", RE2::ErrorMissingBracket)
      .value("ErrorMissingParen", RE2::ErrorMissingParen)
      .value("ErrorUnexpectedParen", RE2::ErrorUnexpectedParen)
      .value("ErrorTrailingBackslash", RE2::ErrorTrailingBackslash)
      .value("ErrorRepeatArgument", RE2::ErrorRepeatArgument)
      .value("ErrorRepeatSize", RE2::ErrorRepeatSize)
      .value("ErrorRepeatOp", RE2::ErrorRepeatOp)
      .value("ErrorBadPerlOp", RE2::ErrorBadPerlOp)
      .value("ErrorBadUTF8", RE2::ErrorBadUTF8)
      .value("ErrorBadNamedCapture", RE2::ErrorBadNamedCapture)
      .value("ErrorPatternTooLarge", RE2::ErrorPatternTooLarge);

  anybind::enum_<RE2::CannedOptions>(m, "CannedOptions")
      .value("DefaultOptions", RE2::DefaultOptions)
      .value("Latin1", RE2::Latin1)
      .value("POSIX", RE2::POSIX)
      .value("Quiet", RE2::Quiet);

  anybind::enum_<Options::Encoding>(m, "Encoding")
      .value("EncodingUTF8", Options::EncodingUTF8)
      .value("EncodingLatin1", Options::EncodingLatin1);

  anybind::class_<Options>(m, "Options", doc("Options for compiling a regular expression."))
      .def(anybind::init<RE2::CannedOptions>{}, doc("Starts from predefined options."), "preset"_a)
      .def_property("maxMem", &Options::max_mem, &Options::set_max_mem,
                    doc("Approximate memory budget in bytes."))
      .def_property("encoding", &Options::encoding, &Options::set_encoding)
      .def_property("posixSyntax", &Options::posix_syntax, &Options::set_posix_syntax)
      .def_property("longestMatch", &Options::longest_match, &Options::set_longest_match)
      .def_property("logErrors", &Options::log_errors, &Options::set_log_errors,
                    doc("Whether to log parse errors to stderr."))
      .def_property("literal", &Options::literal, &Options::set_literal,
                    doc("Matches the pattern as a literal string."))
      .def_property("neverNl", &Options::never_nl, &Options::set_never_nl)
      .def_property("dotNl", &Options::dot_nl, &Options::set_dot_nl)
      .def_property("neverCapture", &Options::never_capture, &Options::set_never_capture)
      .def_property("caseSensitive", &Options::case_sensitive, &Options::set_case_sensitive)
      .def_property("perlClasses", &Options::perl_classes, &Options::set_perl_classes)
      .def_property("wordBoundary", &Options::word_boundary, &Options::set_word_boundary)
      .def_property("oneLine", &Options::one_line, &Options::set_one_line);

  anybind::class_<RE2>(m, "RE2", doc("A compiled regular expression."),
                       anybind::init<std::string_view>{}, "pattern"_a)
      .def(anybind::init<std::string_view, const Options&>{}, "pattern"_a, "options"_a)
      .def_property_readonly("ok", &RE2::ok, doc("Whether the pattern compiled."))
      .def_property_readonly("pattern", &RE2::pattern)
      .def_property_readonly("error", &RE2::error, doc("Compile error, or an empty string."))
      .def_property_readonly("errorArg", &RE2::error_arg)
      .def_property_readonly("errorCode", &RE2::error_code)
      .def_property_readonly("options", &RE2::options, policy::reference_internal)
      .def_property_readonly("numberOfCapturingGroups", &RE2::NumberOfCapturingGroups)
      .def_property_readonly("namedCapturingGroups", &RE2::NamedCapturingGroups,
                             doc("Group index for each named group."))
      .def_property_readonly("capturingGroupNames", &RE2::CapturingGroupNames,
                             doc("Group name for each named group index."))
      .def_property_readonly("programSize", &RE2::ProgramSize)
      .def("match", &match,
           doc("Matches against text[start, end) and returns every group, or undefined."), "text"_a,
           "start"_a = size_t{0}, "end"_a = std::optional<size_t>(), "anchor"_a = RE2::UNANCHORED)
      .def(
          "fullMatch",
          [](const RE2& re, std::string_view text) { return RE2::FullMatch(text, re); },
          doc("Whether the whole text matches."), "text"_a)
      .def(
          "partialMatch",
          [](const RE2& re, std::string_view text) { return RE2::PartialMatch(text, re); },
          doc("Whether part of the text matches."), "text"_a)
      .def(
          "replace",
          [](const RE2& re, std::string text, std::string_view rewrite) {
            RE2::Replace(&text, re, rewrite);
            return text;
          },
          doc("Replaces the first match."), "text"_a,
          "rewrite"_a.doc("Replacement, where \\1 to \\9 insert groups."))
      .def(
          "globalReplace",
          [](const RE2& re, std::string text, std::string_view rewrite) {
            const int count = RE2::GlobalReplace(&text, re, rewrite);
            return ReplaceResult{std::move(text), count};
          },
          doc("Replaces every match."), "text"_a, "rewrite"_a)
      .def(
          "extract",
          [](const RE2& re, std::string_view text,
             std::string_view rewrite) -> std::optional<std::string> {
            std::string out;
            if (!RE2::Extract(text, re, rewrite, &out)) return std::nullopt;
            return out;
          },
          doc("Rewrites the first match, or returns undefined."), "text"_a, "rewrite"_a)
      .def(
          "checkRewriteString",
          [](const RE2& re, std::string_view rewrite) -> std::optional<std::string> {
            std::string error;
            if (re.CheckRewriteString(rewrite, &error)) return std::nullopt;
            return error;
          },
          doc("Returns why a rewrite string is invalid, or undefined."), "rewrite"_a)
      .def_static("quoteMeta", &RE2::QuoteMeta, doc("Escapes every regex metacharacter."),
                  "text"_a);

  anybind::class_<RE2::Set>(m, "RE2Set", doc("Matches many patterns in a single pass."),
                            anybind::init<const Options&, RE2::Anchor>{}, "options"_a, "anchor"_a)
      .def(
          "add",
          [](RE2::Set& set, std::string_view pattern) {
            std::string error;
            const int index = set.Add(pattern, &error);
            if (index < 0) throw std::invalid_argument(error);
            return index;
          },
          doc("Adds a pattern and returns its index."), "pattern"_a)
      .def("compile", &RE2::Set::Compile, doc("Compiles the set. Call before match()."))
      .def(
          "match",
          [](const RE2::Set& set, std::string_view text) {
            std::vector<int> indices;
            set.Match(text, &indices);
            return indices;
          },
          doc("Indices of every pattern that matches."), "text"_a);
}
