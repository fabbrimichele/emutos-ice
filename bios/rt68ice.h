#ifndef RT68ICE_H
#define RT68ICE_H
#ifdef MACHINE_RT68ICE

// General
extern void rt68ice_init(void);

// Screen
void rt68ice_screen_init(void);
ULONG rt68ice_vram_size(void);
WORD rt68ice_get_palette(void);
void rt68ice_setpalette(const UWORD *palette);
WORD rt68ice_setcolor(WORD color_num, WORD color);
void rt68ice_set_vdi_color(WORD color_num, WORD red, WORD green, WORD blue);
void rt68ice_get_vdi_color(WORD color_num, WORD *red, WORD *green, WORD *blue);
void rt68ice_get_current_mode_info(UWORD *planes, UWORD *hz_rez, UWORD *vt_rez);
void rt68ice_setrez(WORD rez, WORD videlmode);
WORD rt68ice_check_moderez(WORD moderez);
void rt68ice_set_screen_mode(UBYTE screen_mode);
void rt68ice_setphys(const UBYTE *addr);
const UBYTE *rt68ice_physbase(void);
void rt68ice_vbl_int(void);

// Serial
void rt68ice_rs232_init(void);
void rt68ice_rs232_int(void);
void rt68ice_rs232_int_c(void);
BOOL rt68ice_rs232_can_write(void);
void rt68ice_rs232_write_byte(UBYTE);
void kprintf_outc_rt68ice_rs232(int);

// MIDI (level-2 receive interrupt, polling output, independent console UART)
void rt68ice_midi_init(void);
void rt68ice_midi_int(void);
void rt68ice_midi_int_c(void);
void rt68ice_midi_rx_byte(UBYTE b);
void rt68ice_midi_rx_error(UBYTE b);
BOOL rt68ice_midi_can_write(void);
void rt68ice_midi_write_byte(UBYTE b);

// Timer
void rt68ice_init_system_timer(void);
void rt68ice_timer_int(void);
void rt68ice_timer_int_c(void);
void rt68ice_call_5ms(void);

// USB
void rt68ice_usb_init(void);
void rt68ice_usb_int(void);
void rt68ice_usb_int_c(void);
void rt68ice_wait_reset_keys_released(void);
void rt68ice_ikbd_writeb(UBYTE b);

#endif /* MACHINE_RT68ICE */
#endif /* RT68ICE_H */
