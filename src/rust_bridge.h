#ifndef ISKRA_RUST_BRIDGE_H
#define ISKRA_RUST_BRIDGE_H

#include "value.h"

/* Registers rust_version()/rust_hash() when the build includes the Rust
 * static library (ISKRA_HAVE_RUST); otherwise it is a no-op. */
void isk_install_rust(VM* vm);

#endif
