#include "kestrel/core/Session.hpp"
#include "kestrel/ops/Registry.hpp"

#include <format>
#include <string>

namespace Kestrel::Ops {

namespace {

auto RequireArgs(std::span<const std::string> args, std::size_t count, std::string_view name)
    -> OpResult {
    if (args.size() < count) {
        return OpResult{.ok = false,
                        .value = {},
                        .error = std::format("{} expects {} argument(s), got {}", name, count,
                                             args.size())};
    }
    return {};
}

} // namespace

void RegisterBuiltinOps(OpRegistry& target) {
    target.Add(OpDescriptor{.name = "editor.text",
                            .signature = "editor.text() -> string",
                            .summary = "Return the whole buffer as text."},
               [](OpContext& context, std::span<const std::string>) -> asio::awaitable<OpResult> {
                   co_return OpResult{.ok = true, .value = context.session.Text(), .error = {}};
               });

    target.Add(
        OpDescriptor{.name = "editor.insert",
                     .signature = "editor.insert(text: string) -> void",
                     .summary = "Insert text at the cursor, expanding newlines."},
        [](OpContext& context, std::span<const std::string> args) -> asio::awaitable<OpResult> {
            if (auto error = RequireArgs(args, 1, "editor.insert"); !error.ok) {
                co_return error;
            }
            context.session.InsertText(args[0]);
            co_return OpResult{};
        });

    target.Add(OpDescriptor{.name = "editor.replace_all",
                            .signature = "editor.replace_all(text: string) -> void",
                            .summary = "Replace the whole buffer and reset the cursor."},
               [](OpContext& context, std::span<const std::string> args) -> asio::awaitable<OpResult> {
                   if (auto error = RequireArgs(args, 1, "editor.replace_all"); !error.ok) {
                       co_return error;
                   }
                   context.session.SetText(args[0]);
                   co_return OpResult{};
               });

    target.Add(OpDescriptor{.name = "editor.save",
                            .signature = "editor.save() -> bool",
                            .summary = "Write the buffer to disk through asio."},
               [](OpContext& context, std::span<const std::string>) -> asio::awaitable<OpResult> {
                   const bool written = co_await context.session.SaveFile();
                   co_return OpResult{.ok = written,
                                      .value = written ? std::string{"true"} : std::string{"false"},
                                      .error = written ? std::string{} : std::string{"write failed"}};
               });

    target.Add(OpDescriptor{.name = "editor.set_status",
                            .signature = "editor.set_status(message: string) -> void",
                            .summary = "Show a message in the status line."},
               [](OpContext& context, std::span<const std::string> args) -> asio::awaitable<OpResult> {
                   if (auto error = RequireArgs(args, 1, "editor.set_status"); !error.ok) {
                       co_return error;
                   }
                   context.session.SetStatus(args[0]);
                   co_return OpResult{};
               });

    target.Add(OpDescriptor{.name = "editor.mode",
                            .signature = "editor.mode() -> string",
                            .summary = "Current editing mode."},
               [](OpContext& context, std::span<const std::string>) -> asio::awaitable<OpResult> {
                   co_return OpResult{
                       .ok = true,
                       .value = std::string{Core::ModeName(context.session.CurrentMode())},
                       .error = {}};
               });

    target.Add(OpDescriptor{.name = "editor.move_cursor",
                            .signature = "editor.move_cursor(rows: int, columns: int) -> void",
                            .summary = "Move the cursor by a relative offset."},
               [](OpContext& context, std::span<const std::string> args) -> asio::awaitable<OpResult> {
                   if (auto error = RequireArgs(args, 2, "editor.move_cursor"); !error.ok) {
                       co_return error;
                   }
                   context.session.MoveCursor(std::stoi(args[0]), std::stoi(args[1]));
                   context.session.Publish();
                   co_return OpResult{};
               });
}

} // namespace Kestrel::Ops
