/* kypd.h - Pmod KYPD 4x4 keypad: columns driven low one at a time, rows read */
#ifndef KYPD_H
#define KYPD_H
void kypd_init(void);
char kypd_poll(void);       /* returns a key ('0'-'9','A'-'F') ONCE per press (debounced), else 0 */
#endif
