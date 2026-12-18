/*
 * The link cable over the network (FireRed/LeafGreen).
 *
 * The 3DS stands in for the cable's first GBA, the master, and the second
 * one is a GBA emulator on the same network: VisualBoyAdvance-M, joining
 * with Link > Start Network > Client, in Cable mode, at this console's
 * address. 3ds_frlg_cable_net.c speaks VBA-M's cable protocol (the 2.2
 * releases') over TCP; 3ds_frlg_cable.c drives the game's multiplayer
 * serial port with it.
 *
 * Plain C types only: both a native translation unit and a game one
 * include this.
 */
#ifndef GUARD_3DS_FRLG_CABLE_H
#define GUARD_3DS_FRLG_CABLE_H

#include <stdbool.h>
#include <stdint.h>

#define CTR_CABLE_PORT 5738 /* VBA-M's default link port */

enum CtrCableState
{
    CTR_CABLE_OFF,      /* not listening */
    CTR_CABLE_WAITING,  /* listening, nobody joined */
    CTR_CABLE_LINKED,   /* the other GBA is in */
    CTR_CABLE_NO_WIFI,  /* no network to listen on */
};

/* Listen for the other GBA (once the game opens its link), and stop. */
void CtrCable_Host(void);
void CtrCable_Stop(void);
/* Once a frame: take a player who knocks, notice one who left. */
void CtrCable_Poll(void);
enum CtrCableState CtrCable_State(void);
/* This console's IPv4 address, first octet in the low byte (0: none). */
uint32_t CtrCable_Address(void);

/*
 * One multiplayer transfer, the master's half-word out and the other GBA's
 * back. `speed` is SIOCNT's baud rate (0-3) and `cycles` the GBA cycles
 * since the last transfer: the other emulator runs that long before it
 * answers, so both games keep the same time. FALSE (and 0xFFFF) when no one
 * is linked or the answer didn't come.
 */
bool CtrCable_Exchange(uint16_t send, uint8_t speed, uint32_t cycles, uint16_t *recv);
/* The same in two halves, so this console can do other work while the
 * other emulator catches up: send now, read the answer later. */
bool CtrCable_Send(uint16_t send, uint8_t speed, uint32_t cycles);
bool CtrCable_Receive(uint16_t *recv);

/* Game side (3ds_frlg_cable.c): CtrCable_Frame right after the VBlank
 * sends the frame's first transfer; CtrCable_FrameEnd, when the frame's
 * work is done, takes its answer and runs the rest of the frame's
 * transfers. */
void CtrCable_Frame(void);
void CtrCable_FrameEnd(void);

/* Leaving the app or sleeping: say goodbye and close everything. */
void CtrCable_Shutdown(void);

#endif /* GUARD_3DS_FRLG_CABLE_H */
