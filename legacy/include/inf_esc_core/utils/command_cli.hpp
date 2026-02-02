#pragma once
/*
 * include/inf_esc_core/utils/command_cli.hpp
 * [placeholder-version: command_cli.hpp v1]
 *
 * @file command_cli.hpp
 * @brief Lightweight ASCII command-line interface for ESC control.
 *
 * The command CLI parses line-based ASCII commands from a byte stream
 * (e.g. UART, USB CDC, TCP) and dispatches them via user-provided callbacks.
 *
 * Supported commands (case-insensitive):
 *   - ARM
 *   - DISARM
 *   - CLEAR_FAULTS
 *   - SET_IQ <float>
 *   - SET_ID <float>
 *   - GET_STATUS
 *
 * Typical usage:
 *   inf_esc_core::CommandCli cli;
 *   inf_esc_core::CommandCallbacks cbs{...};
 *   cli.set_callbacks(cbs);
 *   // in RX ISR or task:
 *   cli.feed(rx_buf, rx_len);
 */

#include <cstdint>
#include <cstddef>
#include <functional>
#include <string_view>
#include <string>

namespace inf_esc_core {

/// Callback bundle for the command CLI.
struct CommandCallbacks {
    /// Called when "ARM" is received.
    std::function<void()>        arm;
    /// Called when "DISARM" is received.
    std::function<void()>        disarm;
    /// Called when "CLEAR_FAULTS" is received.
    std::function<void()>        clear_faults;
    /// Called when "SET_IQ <value>" is received.
    std::function<void(float)>   set_iq;
    /// Called when "SET_ID <value>" is received.
    std::function<void(float)>   set_id;
    /// Called when "GET_STATUS" is received; typically triggers telemetry.
    std::function<void()>        get_status;
};

/**
 * @class CommandCli
 * @brief Line-based ASCII command parser and dispatcher.
 *
 * Bytes are appended via feed(), buffered until a newline ('\n') is seen,
 * and then parsed as a single command line. Unknown commands are ignored
 * silently to keep the CLI robust against noise or future extensions.
 */
class CommandCli {
public:
    /// Install callbacks. All fields are optional and may be left empty.
    void set_callbacks(const CommandCallbacks& cb) { cb_ = cb; }

    /**
     * @brief Feed a chunk of RX bytes into the parser.
     *
     * The internal buffer accumulates bytes until a newline ('\n') is found.
     * Complete lines are parsed and dispatched to callbacks.
     *
     * @param data Pointer to received bytes.
     * @param n    Number of bytes in the chunk.
     * @return Number of bytes consumed from @p data (always == n currently).
     */
    std::size_t feed(const char* data, std::size_t n);

private:
    /// Handle a single, newline-stripped line (without trailing CR).
    void handle_line_(std::string_view line);
    /// Parse a float from a view using C-locale semantics.
    static float parse_float_(std::string_view s, bool& ok);

    CommandCallbacks cb_{};
    std::string      buf_;  ///< Accumulated partial RX buffer until newline.
};

} // namespace inf_esc_core
