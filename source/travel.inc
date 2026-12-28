/* Unity-build module order: shared context, terrain, bridge, input, menus,
 * burial transactions, and the native whistle session. Keep this order
 * because private declarations and native hook state are shared. */
#include "travel_context.inc"
#include "terrain.inc"
#include "rpc_bridge.inc"
#include "burial_input.inc"
#include "native_menus.inc"
#include "burial.inc"
#include "travel_session.inc"
