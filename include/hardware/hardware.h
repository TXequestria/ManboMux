#ifndef MANBOMUX_HARDWARE_H_GUARD
#define MANBOMUX_HARDWARE_H_GUARD

// Define the same single board macro in every translation unit. Defining a
// macro to 0 still selects it. The BSP describes wiring, active ports and
// silicon. vlan_policy.h checks how the active ports are grouped.
#ifdef XIAOMIMUX
    #ifdef SIRIVISIONMUX
        #error "you can only supply one of xiaomi or sirivision"
    #endif
    #include "xiaomi_mux.h"
#elif defined(SIRIVISIONMUX)
    #include "sirivision_mux.h"
#else
    #error "you must supply at least one of xiaomi or sirivision"
#endif

// The N variant (1) takes a different PHY and SerDes path from non-N (0).
// A missing definition must never silently select the latter.
#ifndef IS_CHIPSET_N
#error "IS_CHIPSET_N must be defined by the BSP."
#elif (IS_CHIPSET_N != 0) && (IS_CHIPSET_N != 1)
#error "IS_CHIPSET_N must be either 0 or 1."
#endif

#endif
