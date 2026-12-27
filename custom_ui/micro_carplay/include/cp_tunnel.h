/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_TUNNEL_H
#define CP_TUNNEL_H

#include "cp_buf.h"

/* A side connection of the session carries iAP2, so it goes on when the phone drops Bluetooth.
 * Moves the iAP2 data of the whole packages at the front of `in` to `out`. False if it isn't valid. */
bool cp_tunnel_take(cp_buf *in, cp_buf *out);

#endif
