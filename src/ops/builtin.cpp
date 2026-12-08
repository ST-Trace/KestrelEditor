#include "kestrel/core/session.hpp"
#include "kestrel/ops/registry.hpp"

#include <format>
#include <string>

namespace kestrel::ops {

namespace {

auto require_args(std::span<const std::string> args, std::size_t count,
                  std::string_view name) -> op_result {
    if (args.size() < count) {
        return op_result{.ok = false,
                         .value = {},
                         .error = std::format("{} expects {} argument(s), got {}", name, count,
                                              args.size())};
    }
    return {};
}

} // namespace

void register_builtin_ops(registry& target) {
    target.add(op_descriptor{.name = "editor.text",
                             .signature = "editor.text() -> string",
                             .summary = "Return the whole buffer as text."},
               [](op_context& context, std::span<const std::string>) -> asio::awaitable<op_result> {
                   co_return op_result{.ok = true, .value = context.session.text(), .error = {}};
               });

    target.add(
        op_descriptor{.name = "editor.insert",
                      .signature = "editor.insert(text: string) -> void",
                      .summary = "Insert text at the cursor, expanding newlines."},
        [](op_context& context, std::span<const std::string> args) -> asio::awaitable<op_result> {
            if (auto error = require_args(args, 1, "editor.insert"); !error.ok) {
                co_return error;
            }
            context.session.insert_text(args[0]);
            co_return op_result{};
        });

    target.add(op_descriptor{.name = "editor.replace_all",
                             .signature = "editor.replace_all(text: string) -> void",
                             .summary = "Replace the whole buffer and reset the cursor."},
               [](op_context& context, std::span<const std::string> args) -> asio::awaitable<op_result> {
                   if (auto error = require_args(args, 1, "editor.replace_all"); !error.ok) {
                       co_return error;
                   }
                   context.session.set_text(args[0]);
                   co_return op_result{};
               });

    target.add(op_descriptor{.name = "editor.save",
                             .signature = "editor.save() -> void",
                             .summary = "Write the buffer to disk through asio."},
               [](op_context& context, std::span<const std::string>) -> asio::awaitable<op_result> {
                   co_await context.session.save();
                   co_return op_result{};
               });

    target.add(op_descriptor{.name = "editor.set_status",
                             .signature = "editor.set_status(message: string) -> void",
                             .summary = "Show a message in the status line."},
               [](op_context& context, std::span<const std::string> args) -> asio::awaitable<op_result> {
                   if (auto error = require_args(args, 1, "editor.set_status"); !error.ok) {
                       co_return error;
                   }
                   context.session.set_status(args[0]);
                   co_return op_result{};
               });

    target.add(op_descriptor{.name = "editor.mode",
                             .signature = "editor.mode() -> string",
                             .summary = "Current editing mode."},
               [](op_context& context, std::span<const std::string>) -> asio::awaitable<op_result> {
                   co_return op_result{.ok = true,
                                       .value = std::string{core::mode_name(context.session.current_mode())},
                                       .error = {}};
               });

    target.add(op_descriptor{.name = "editor.move_cursor",
                             .signature = "editor.move_cursor(rows: int, columns: int) -> void",
                             .summary = "Move the cursor by a relative offset."},
               [](op_context& context, std::span<const std::string> args) -> asio::awaitable<op_result> {
                   if (auto error = require_args(args, 2, "editor.move_cursor"); !error.ok) {
                       co_return error;
                   }
                   const auto rows = std::stoi(args[0]);
                   const auto columns = std::stoi(args[1]);
                   context.session.move_cursor(rows, columns);
                   co_return op_result{};
               });
}

} // namespace kestrel::ops
