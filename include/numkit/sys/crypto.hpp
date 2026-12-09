// include/numkit/sys/crypto.hpp
//
// In-memory cryptographic digest builtins backed by keel::crypto.
#pragma once

#include <numkit/sys/plugin.hpp>

namespace numkit::sys {

/// Register `java.security.MessageDigest` class and static factory/comparison builtins.
void registerCryptoBuiltins(PluginContext &ctx);

} // namespace numkit::sys
