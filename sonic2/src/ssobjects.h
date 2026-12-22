/* ssobjects.h - what the special stage's objects share with each other and the object loop. */
#ifndef SSOBJECTS_H
#define SSOBJECTS_H

#include <stdbool.h>

/* loc_35D6E: the checkpoint's message d0 (4 or 6), its second line under the first (ssmessages.c) */
void ss_print_message(void);

/* An object that drops RunObjects' return address (Obj59, the emerald taken) returns from
 * RunObjects itself: it says so here, and the loop (objects.c) returns at once. */
extern bool run_objects_dropped;
#define RunObjects_return       0x015FDAu   /* the address dropped: the original leaves it in d0 */

#endif
