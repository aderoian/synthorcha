#ifndef __SYNTHORCHA_UNIFIED_DIFF_H__
#define __SYNTHORCHA_UNIFIED_DIFF_H__

#include <optional>
#include <string>
#include <string_view>

namespace synthorcha {

/**
 * Apply a single-file unified diff to file contents.
 * @param file_text Current file body (use empty string for new files when the diff uses --- /dev/null).
 * @param diff_text Unified diff (---/+++ lines, @@ hunks, context +/- lines).
 * @param error_out Filled with a human-readable message on failure.
 * @return Patched file contents, or std::nullopt on error.
 */
std::optional<std::string> apply_unified_diff(std::string_view file_text, std::string_view diff_text,
                                              std::string &error_out);

} // namespace synthorcha

#endif /* __SYNTHORCHA_UNIFIED_DIFF_H__ */
