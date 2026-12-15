#ifndef MANBOMUX_EARLY_LOCKDOWN_H_GUARD
#define MANBOMUX_EARLY_LOCKDOWN_H_GUARD
// In managed mode, request isolation of the external ports and disable
// the CPU NIC. Keep the isolation rows empty until policy installation ends.
void early_lockdown(void);
#endif
