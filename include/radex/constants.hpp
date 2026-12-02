#ifndef __RADEX_CONSTANTS_HPP__
#define __RADEX_CONSTANTS_HPP__

#include <string>

/// Environment variable naming which backend to use (e.g. "dragon",
/// "smartredis").
inline const std::string RADEX_STORE_VAR = "RADEX_STORE";
/// Environment variable holding backend-specific connection options.
inline const std::string RADEX_STORE_OPTS_VAR = "RADEX_STORE_OPTS";
/// Environment variable overriding the default backend connection timeout.
inline const std::string RADEX_CONNECTION_TIMEOUT_VAR =
    "RADEX_CONNECTION_TIMEOUT";
/// Default backend connection timeout, in seconds, if
/// `RADEX_CONNECTION_TIMEOUT` is unset.
constexpr unsigned int RADEX_DEFAULT_CONNECTION_TIMEOUT_SECONDS = 5;

/// Environment variable overriding how many Dragon calls a process lets in at
/// once (0 lets every call in at once); see the thread contract in
/// `radex/dragon.hpp`.
inline const std::string RADEX_DRAGON_CALLS_VAR = "RADEX_DRAGON_CALLS";
/// Default number of Dragon calls in at once, if `RADEX_DRAGON_CALLS` is
/// unset.
constexpr unsigned int RADEX_DEFAULT_DRAGON_CALLS = 1;
/// Environment variable overriding how long, in milliseconds, a Dragon call
/// holds back the calls waiting to go in, at most (from 1 ms to a day).
inline const std::string RADEX_DRAGON_CALL_AGE_VAR = "RADEX_DRAGON_CALL_AGE";
/// Default for `RADEX_DRAGON_CALL_AGE`, in milliseconds, if it is unset.
constexpr unsigned int RADEX_DEFAULT_DRAGON_CALL_AGE_MILLISECONDS = 10;

/// Environment variable overriding the default `wait_for_*` poll interval.
inline const std::string RADEX_POLL_INTERVAL_VAR = "RADEX_POLL_INTERVAL";
/// Default `wait_for_*` poll interval, in milliseconds, if
/// `RADEX_POLL_INTERVAL` is unset.
constexpr unsigned int RADEX_DEFAULT_POLL_INTERVAL_MILLISECONDS = 100;

#endif
