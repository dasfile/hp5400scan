/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_CANCEL_H
#define HP5400_CANCEL_H

void cancel_init(void);
void cancel_reset(void);
int cancel_requested(void);

#endif /* HP5400_CANCEL_H */
