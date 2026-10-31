//
// Copyright © 2026 Jonatan Nevo.
// Distributed under the MIT license (see LICENSE file).
//

module;

#include <CoreFoundation/CoreFoundation.h>
#include <crt_externs.h>
#include <cstdlib>
#include <pwd.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "portal/core/log_macros.h"

module portal.core.os.platform;

import std;
import portal.core.log;

static CFBundleRef s_bundle_instance; // NOLINT (cppcoreguidelines-avoid-non-const-global-variables)

namespace
{

constexpr auto DEFAULT_PATH_BUFFER_SIZE = 16384;

[[maybe_unused]] std::filesystem::path get_home()
{
    std::filesystem::path res;

    const unsigned int uid = getuid();
    // NOLINTNEXTLINE(concurrency-mt-unsafe)
    const char* home_env = std::getenv("HOME");
    if (uid != 0 && home_env != nullptr)
    {
        // Ignore "HOME" if root
        res = home_env;
        return res;
    }

    passwd* pw = nullptr;
    passwd pwd{};

    int64_t buffer_size = sysconf(_SC_GETPW_R_SIZE_MAX);
    if (buffer_size < 1)
    {
        buffer_size = DEFAULT_PATH_BUFFER_SIZE;
    }

    std::vector<char> buffer(buffer_size);
    int error_code = getpwuid_r(uid, &pwd, buffer.data(), buffer.size(), &pw);
    while (error_code == ERANGE)
    {
        // Buffer was too small
        buffer_size *= 2;
        buffer.resize(buffer_size);
        error_code = getpwuid_r(uid, &pwd, buffer.data(), buffer.size(), &pw);
    }

    if (error_code != 0)
        throw std::runtime_error("Failed to get passwd struct");

    const char* temp_res = pw->pw_dir;
    if (temp_res == nullptr)
        throw std::runtime_error("User has no home directory");

    res = temp_res;
    return res;
}

[[maybe_unused]] auto get_bundle()
{
    if (s_bundle_instance == nullptr)
        s_bundle_instance = CFBundleGetMainBundle();
    return s_bundle_instance;
}

} // namespace

namespace portal::os
{
static auto& logger = log::get_logger("portal.os.macos"); // NOLINT (cppcoreguidelines-avoid-non-const-global-variables)

namespace
{

    bool default_run_process(const ProcessCommand& command)
    {
        std::vector<const char*> argv;
        argv.reserve(command.arguments.size() + 2);

        argv.push_back(command.executable.c_str());
        for (const std::string& argument: command.arguments)
        {
            argv.push_back(argument.c_str());
        }
        argv.push_back(nullptr);

        pid_t pid{};
        const int spawn_result = posix_spawnp(
                &pid,
                command.executable.c_str(),
                nullptr,
                nullptr,
                const_cast<char* const*>(argv.data()), // NOLINT (cppcoreguidelines-pro-type-const-cast)
                *_NSGetEnviron()
        );
        if (spawn_result != 0)
        {
            return false;
        }

        int status{};
        if (waitpid(pid, &status, 0) == -1)
        {
            return false;
        }

        return WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }

    // NOLINTNEXTLINE (cppcoreguidelines-avoid-non-const-global-variables)
    ProcessRunner g_process_runner;

    // Resolves `path` to an existing canonical path, logging and returning nullopt on failure.
    std::optional<std::filesystem::path> resolve_existing(const std::filesystem::path& path)
    {
        if (path.empty())
        {
            LOGGER_WARN("Cannot open an empty path")
            return std::nullopt;
        }

        std::error_code error;
        std::filesystem::path canonical_path = std::filesystem::canonical(path, error);
        if (error)
        {
            LOGGER_WARN("Cannot resolve path '{}': {}", path.string(), error.message());
            return std::nullopt;
        }
        return canonical_path;
    }

    struct CFReleaser
    {
        void operator()(CFTypeRef ref) const
        {
            if (ref != nullptr)
                CFRelease(ref);
        }
    };

    using UniqueCFString = std::unique_ptr<std::remove_pointer_t<CFStringRef>, CFReleaser>;

    UniqueCFString make_cf_string(const std::string_view text)
    {
        return UniqueCFString{CFStringCreateWithBytes(
                kCFAllocatorDefault,
                reinterpret_cast<const UInt8*>(text.data()), // NOLINT (cppcoreguidelines-pro-type-reinterpret-cast)
                static_cast<CFIndex>(text.size()),
                kCFStringEncodingUTF8,
                static_cast<Boolean>(false)
        )};
    }

    CFOptionFlags to_alert_level(const IconType icon)
    {
        switch (icon)
        {
            case IconType::Info:
            case IconType::Question:
                return kCFUserNotificationNoteAlertLevel;
            case IconType::Warning:
                return kCFUserNotificationCautionAlertLevel;
            case IconType::Error:
                return kCFUserNotificationStopAlertLevel;
        }
        return kCFUserNotificationPlainAlertLevel;
    }

    // Buttons for a message box type, in CFUserNotification order (default, alternate, other).
    // Empty labels are omitted from the alert.
    struct MessageBoxButtons
    {
        std::string_view default_label = "OK";
        MessageBoxButton default_button = MessageBoxButton::OK;
        std::string_view alternate_label;
        MessageBoxButton alternate_button = MessageBoxButton::Cancel;
        std::string_view other_label;
        MessageBoxButton other_button = MessageBoxButton::Cancel;
    };

    MessageBoxButtons get_buttons(const MessageBoxType type)
    {
        using enum MessageBoxButton;
        switch (type)
        {
            case MessageBoxType::OK:
                return {};
            case MessageBoxType::OKCancel:
                return {.alternate_label = "Cancel"};
            case MessageBoxType::YesNo:
                return {.default_label = "Yes", .default_button = Yes, .alternate_label = "No", .alternate_button = No};
            case MessageBoxType::YesNoCancel:
                return {.default_label = "Yes",
                        .default_button = Yes,
                        .alternate_label = "No",
                        .alternate_button = No,
                        .other_label = "Cancel"};
            case MessageBoxType::TryAgainContinueCancel:
                return {.default_label = "Try Again",
                        .default_button = TryAgain,
                        .alternate_label = "Continue",
                        .alternate_button = Continue,
                        .other_label = "Cancel"};
        }
        return {};
    }

} // namespace

bool run_process(const ProcessCommand& command)
{
    return g_process_runner ? g_process_runner(command) : default_run_process(command);
}

void set_process_runner(ProcessRunner runner)
{
    g_process_runner = std::move(runner);
}

bool open_externally(const std::filesystem::path& path)
{
    const auto resolved = resolve_existing(path);
    if (!resolved)
    {
        return false;
    }

    return run_process({.executable = "open", .arguments = {resolved->string()}});
}

bool open_directory_in_explorer(const std::filesystem::path& path)
{
    const auto resolved = resolve_existing(path);
    if (!resolved)
    {
        return false;
    }

    return run_process({.executable = "open", .arguments = {resolved->string()}});
}

bool show_file_in_explorer(const std::filesystem::path& path)
{
    const auto resolved = resolve_existing(path);
    if (!resolved)
    {
        return false;
    }

    // -R reveals (selects) the item in Finder.
    return run_process({.executable = "open", .arguments = {"-R", resolved->string()}});
}

MessageBoxButton open_message_box(
        const std::string_view title,
        const std::string_view message,
        const MessageBoxType type,
        const IconType icon
)
{
    const auto fallback = type == MessageBoxType::OK ? MessageBoxButton::OK : MessageBoxButton::Cancel;
    const auto buttons = get_buttons(type);

    const auto cf_title = make_cf_string(title);
    const auto cf_message = make_cf_string(message);
    const auto cf_default = make_cf_string(buttons.default_label);
    const auto cf_alternate = buttons.alternate_label.empty() ? nullptr : make_cf_string(buttons.alternate_label);
    const auto cf_other = buttons.other_label.empty() ? nullptr : make_cf_string(buttons.other_label);

    CFOptionFlags response{};
    const SInt32 result = CFUserNotificationDisplayAlert(
            0,
            to_alert_level(icon),
            nullptr,
            nullptr,
            nullptr,
            cf_title.get(),
            cf_message.get(),
            cf_default.get(),
            cf_alternate.get(),
            cf_other.get(),
            &response
    );
    if (result != 0)
    {
        LOGGER_WARN("Failed to display message box (error {})", result);
        return fallback;
    }

    // The low two bits of the response hold the button index; the rest are checkbox/popup flags.
    switch (response & 0x3U)
    {
        case kCFUserNotificationDefaultResponse:
            return buttons.default_button;
        case kCFUserNotificationAlternateResponse:
            return buttons.alternate_button;
        case kCFUserNotificationOtherResponse:
            return buttons.other_button;
        default:
            return fallback;
    }
}

bool open_notification_popup(const std::string_view title, const std::string_view message, const IconType icon)
{
    // Pass title and message as script arguments so they never need AppleScript escaping.
    const bool shown = run_process(
            {.executable = "osascript",
             .arguments = {
                     "-e",
                     "on run argv",
                     "-e",
                     "display notification (item 2 of argv) with title (item 1 of argv)",
                     "-e",
                     "end run",
                     std::string{title},
                     std::string{message}
             }}
    );
    if (shown)
    {
        return true;
    }

    LOGGER_WARN("No notification backend available, falling back to a message box")
    open_message_box(title, message, MessageBoxType::OK, icon);
    return true;
}

SpinLock Environment::lock;

std::optional<std::string> Environment::get(const std::string& name)
{
    const std::unique_lock guard(lock);

    const char* val = std::getenv(name.c_str()); // NOLINT(concurrency-mt-unsafe)
    if (val == nullptr)
        return std::nullopt;

    return {val};
}

std::string Environment::get(const std::string& name, const std::string& default_value)
{
    auto val = get(name);
    if (!val)
        return default_value;

    return *val;
}

bool Environment::has(const std::string& name)
{
    const std::unique_lock guard(lock);

    return std::getenv(name.c_str()) != nullptr; // NOLINT(concurrency-mt-unsafe)
}

std::expected<void, std::error_code> Environment::set(const std::string& name, const std::string& value)
{
    const std::unique_lock guard(lock);

    const auto res = ::setenv(name.c_str(), value.c_str(), 1); // NOLINT(concurrency-mt-unsafe)
    if (res != 0)
    {
        return std::unexpected{std::error_code{errno, std::generic_category()}};
    }

    return {};
}

bool is_debugger_connected()
{
    // Apple QA1361: a traced process has P_TRACED set in its kinfo_proc flags
    std::array<int, 4> mib = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    kinfo_proc info{};
    size_t size = sizeof(info);
    if (sysctl(mib.data(), std::size(mib), &info, &size, nullptr, 0) != 0)
        return false;

    return (static_cast<unsigned int>(info.kp_proc.p_flag) & P_TRACED) != 0;
}

} // namespace portal::os
