#ifndef ISKRA_LUA_BRIDGE_H
#define ISKRA_LUA_BRIDGE_H

#include "value.h"

/* Registers the `lua` namespace and its native functions. The Lua state is
 * created lazily on first use and is local to the current VM. */
void isk_install_lua(VM* vm);

/* Closes the Lua state if it belongs to `vm`. Called when a VM is freed. */
void isk_lua_shutdown(VM* vm);

#endif
