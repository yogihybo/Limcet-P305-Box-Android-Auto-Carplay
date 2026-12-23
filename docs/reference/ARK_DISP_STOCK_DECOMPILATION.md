# Decompiled Stock `ark_disp` Driver Functions

Sub-reference for [docs/reference/DISPLAY_SUBSYSTEM.md](DISPLAY_SUBSYSTEM.md) ([Device Guide §1.0 Hardware](../guide/DEVICE_GUIDE.md#10-hardware) — Display adapter/LCD Display rows).

**Status:** Raw reference material — a Ghidra decompile dump of every stock `ark_disp` driver
function, kept verbatim as source-of-truth for the analysis and conclusions in
`docs/reference/DISPLAY_SUBSYSTEM.md`. Not narrative; nothing here is summarized or edited beyond
this header.

## Function: `aead_null_givdecrypt` (@ 8019e328)

```c

void aead_null_givdecrypt(int param_1)

{
  (**(code **)(*(int *)(param_1 + 0x50) + 0xc))(param_1 + 0x40);
  return;
}


```

## Function: `skcipher_null_givdecrypt` (@ 8019ed24)

```c

void skcipher_null_givdecrypt(int param_1)

{
  (**(code **)(*(int *)(param_1 + 0x50) + 0xc))(param_1 + 0x40);
  return;
}


```

## Function: `no_givdecrypt` (@ 8019eda8)

```c

undefined4 no_givdecrypt(void)

{
  return 0xffffffda;
}


```

## Function: `screen_glyph` (@ 801fa90c)

```c

ushort screen_glyph(int param_1,int param_2)

{
  ushort uVar1;
  ushort *puVar2;
  code *pcVar3;
  
  pcVar3 = *(code **)(*(int *)(param_1 + 0x84) + 0x5c);
  if (pcVar3 == (code *)0x0) {
    puVar2 = (ushort *)(param_2 + *(int *)(param_1 + 0x78));
  }
  else {
    puVar2 = (ushort *)(*pcVar3)();
  }
  uVar1 = *puVar2 & 0xff;
  if ((*puVar2 & *(ushort *)(param_1 + 0xb4)) != 0) {
    uVar1 = uVar1 | 0x100;
  }
  return uVar1;
}


```

## Function: `redraw_screen` (@ 801fac88)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void redraw_screen(uint param_1,int param_2,undefined4 param_3,undefined4 param_4)

{
  byte bVar1;
  int iVar2;
  code *pcVar3;
  uint uVar4;
  uint uVar5;
  char cVar6;
  char cVar7;
  char cVar8;
  char cVar9;
  byte in_Q;
  
  iVar2 = is_console_locked();
  if ((iVar2 == 0) && (iRam805ef9dc == 0)) {
    warn_slowpath_null(&UNK_8050cbd0,0x2a2);
  }
  if (param_1 == 0) {
    return;
  }
  if (param_2 == 0) {
    hide_cursor(param_1);
  }
  else {
    uVar4 = *(uint *)(uRam805f9818 * 0x14 + -0x7fa066cc);
    if (uVar4 == param_1) {
      return;
    }
    uVar5 = **(uint **)(param_1 + 0x19c);
    **(uint **)(param_1 + 0x19c) = param_1;
    uRam805f9818 = (uint)*(ushort *)(param_1 + 0x5c);
    hide_cursor(uVar4);
    if (**(uint **)(uVar4 + 0x19c) != uVar4) {
      iVar2 = is_console_locked();
      if ((iVar2 == 0) && (iRam805ef9dc == 0)) {
        warn_slowpath_null(&UNK_8050cbd0,0x289);
      }
      pcVar3 = *(code **)(*(int *)(uVar4 + 0x84) + 0x50);
      if (pcVar3 != (code *)0x0) {
        (*pcVar3)(uVar4);
      }
      set_origin(uVar4);
    }
    if (iRam805f9e28 != 0) {
      sysfs_notify(iRam805f9e28 + 8,0,&UNK_804e6234,0x805f9810,param_4);
    }
    cVar8 = uVar5 <= param_1;
    cVar9 = SBORROW4(param_1,uVar5);
    cVar6 = (int)(param_1 - uVar5) < 0;
    cVar7 = param_1 == uVar5;
    if ((bool)cVar7) {
      set_cursor(param_1);
      goto code_r0x801fae44;
    }
  }
  bVar1 = *(byte *)(param_1 + 0x12f);
  set_origin(param_1);
  iVar2 = (**(code **)(*(int *)(param_1 + 0x84) + 0x28))(param_1);
  set_palette(param_1);
  if ((*(byte *)(param_1 + 0x12f) & 1) != (bVar1 & 1)) {
    update_attr(param_1);
    clear_buffer_attributes(param_1);
  }
  if (((iVar2 != 0) && (*(char *)(param_1 + 0x90) != '\x01')) ||
     ((iRam805ef9dc != 0 && ((*(char *)(param_1 + 0x1a8) != '\0' && (-1 < iRam805ef500)))))) {
    do_update_region(param_1,*(undefined4 *)(param_1 + 0x70),*(uint *)(param_1 + 0x8c) >> 1);
  }
  set_cursor(param_1);
  cVar6 = param_2 < 0;
  cVar8 = '\x01';
  cVar9 = '\0';
  cVar7 = '\0';
  if (param_2 == 0) {
    return;
  }
code_r0x801fae44:
  disableIRQinterrupts();
  uVar5 = _UNK_805d5094 | 1;
  uVar4 = _UNK_805d5094 & 1;
  _UNK_805d5094 = uVar5;
  if (uVar4 == 0) {
    __tasklet_schedule(&UNK_805d5090,
                       (uint)(byte)(cVar6 << 4 | cVar7 << 3 | cVar8 << 2 | cVar9 << 1 | in_Q) <<
                       0x1b);
  }
  compute_shiftstate();
  notify_update(param_1);
  return;
}


```

## Function: `blank_screen_t` (@ 801fbf78)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void blank_screen_t(void)

{
  int iVar1;
  
  iVar1 = keventd_up();
  if (iVar1 == 0) {
    mod_timer(_UNK_801fbfd4,_UNK_805ca8c8 + iRam805f9ff4 * 100);
    return;
  }
  uRam805fa000 = 1;
  schedule_work(_UNK_801fbfd8);
  return;
}


```

## Function: `do_blank_screen` (@ 801fc834)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* WARNING: Restarted to delay deadcode elimination for space: ram */

void do_blank_screen(int param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  code *pcVar2;
  int iVar3;
  
  iVar3 = *(int *)(iRam805f9818 * 0x14 + -0x7fa066cc);
  iVar1 = is_console_locked();
  if ((iVar1 == 0) && (iRam805ef9dc == 0)) {
    warn_slowpath_null(&UNK_8050cbd0,0xe91);
  }
  if (iRam805f9810 != 0) {
    if (iRam805f9ff8 == 2) {
      iRam805f9ff8 = 0;
      pcVar2 = *(code **)(*(int *)(iVar3 + 0x84) + 0x2c);
      (*pcVar2)(iVar3,iRam805f9e20 + 1,0,pcVar2,param_4);
      return;
    }
    return;
  }
  if (param_1 != 0) {
    hide_cursor(iVar3);
    iVar1 = is_console_locked();
    if ((iVar1 == 0) && (iRam805ef9dc == 0)) {
      warn_slowpath_null(&UNK_8050cbd0,0x289);
    }
    pcVar2 = *(code **)(*(int *)(iVar3 + 0x84) + 0x50);
    if (pcVar2 != (code *)0x0) {
      (*pcVar2)(iVar3);
    }
    (**(code **)(*(int *)(iVar3 + 0x84) + 0x2c))(iVar3,0xffffffff,1);
    iRam805f9810 = iRam805f9818 + 1;
    iRam805f9ff8 = 0;
    set_origin(iVar3);
    return;
  }
  if (iRam805f9ff8 == 1) {
    iRam805f9ff8 = 0;
    if (*(char *)(iVar3 + 0x90) != '\0') {
      iRam805f9810 = iRam805f9818 + 1;
      return;
    }
    hide_cursor(iVar3);
    del_timer(_UNK_801fcb10);
    uRam805fa000 = 0;
    iVar1 = is_console_locked();
    if ((iVar1 == 0) && (iRam805ef9dc == 0)) {
      warn_slowpath_null(&UNK_8050cbd0,0x289);
    }
    pcVar2 = *(code **)(*(int *)(iVar3 + 0x84) + 0x50);
    if (pcVar2 != (code *)0x0) {
      (*pcVar2)(iVar3);
    }
    iVar1 = 1;
    if (iRam805fa008 == 0) {
      iVar1 = iRam805f9e20 + 1;
    }
    iVar1 = (**(code **)(*(int *)(iVar3 + 0x84) + 0x2c))(iVar3,iVar1,0);
    iRam805f9810 = iRam805f9818 + 1;
    if (iVar1 != 0) {
      set_origin(iVar3);
    }
    if ((pcRam805fa00c != (code *)0x0) && (iVar1 = (*pcRam805fa00c)(1), iVar1 != 0)) {
      return;
    }
    if ((iRam805fa008 != 0) && (iRam805f9e20 != 0)) {
      iRam805f9ff8 = 2;
      mod_timer(_UNK_801fcb10,iRam805fa008 + _UNK_805ca8c8);
    }
    vt_event_post(2,*(undefined2 *)(iVar3 + 0x5c));
    return;
  }
  return;
}


```

## Function: `invert_screen` (@ 801fcfa0)

```c

void invert_screen(int param_1,int param_2,int param_3,int param_4)

{
  ushort uVar1;
  int iVar2;
  ushort *puVar3;
  int iVar4;
  code *pcVar5;
  ushort *puVar6;
  
  iVar4 = param_4;
  iVar2 = is_console_locked();
  if ((iVar2 == 0) && (iRam805ef9dc == 0)) {
    warn_slowpath_null(&UNK_8050cbd0,0x1cf);
  }
  param_3 = param_3 / 2;
  if (param_4 == 0) {
    puVar6 = (ushort *)(param_2 + *(int *)(param_1 + 0x70));
  }
  else {
    pcVar5 = *(code **)(*(int *)(param_1 + 0x84) + 0x5c);
    if (pcVar5 == (code *)0x0) {
      puVar6 = (ushort *)(param_2 + *(int *)(param_1 + 0x78));
    }
    else {
      puVar6 = (ushort *)(*pcVar5)(param_1,param_2);
    }
  }
  pcVar5 = *(code **)(*(int *)(param_1 + 0x84) + 0x58);
  if (pcVar5 == (code *)0x0) {
    if ((*(byte *)(param_1 + 0x12f) & 1) == 0) {
      iVar4 = param_3 + -1;
      puVar3 = puVar6;
      if (param_3 != 0) {
        do {
          *puVar3 = *puVar3 ^ 0x800;
          iVar4 = iVar4 + -1;
          puVar3 = puVar3 + 1;
        } while (iVar4 != -1);
      }
    }
    else if (*(short *)(param_1 + 0xb4) == 0x100) {
      iVar4 = param_3 + -1;
      puVar3 = puVar6;
      if (param_3 != 0) {
        do {
          uVar1 = *puVar3;
          *puVar3 = (ushort)((uVar1 & 0xe00) << 4) | (ushort)((int)(uVar1 & 0xe000) >> 4) |
                    uVar1 & 0x11ff;
          iVar4 = iVar4 + -1;
          puVar3 = puVar3 + 1;
        } while (iVar4 != -1);
      }
    }
    else {
      iVar4 = param_3 + -1;
      puVar3 = puVar6;
      if (param_3 != 0) {
        do {
          uVar1 = *puVar3;
          *puVar3 = (ushort)((uVar1 & 0x700) << 4) | (ushort)((int)(uVar1 & 0x7000) >> 4) |
                    uVar1 & 0x88ff;
          iVar4 = iVar4 + -1;
          puVar3 = puVar3 + 1;
        } while (iVar4 != -1);
      }
    }
  }
  else {
    (*pcVar5)(param_1,puVar6,param_3,pcVar5,iVar4);
  }
  if (**(int **)(param_1 + 0x19c) != param_1) {
    return;
  }
  if (iRam805f9810 != 0) {
    return;
  }
  do_update_region(**(int **)(param_1 + 0x19c),puVar6,param_3);
  return;
}


```

## Function: `do_unblank_screen` (@ 801fd590)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void do_unblank_screen(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  int iVar2;
  
  iVar1 = is_console_locked();
  if ((iVar1 == 0) && (iRam805ef9dc == 0)) {
    warn_slowpath_null(&UNK_8050cbd0,0xed4);
  }
  iVar1 = iRam805f9818;
  uRam805fa018 = 0;
  if (iRam805f9810 == 0) {
    return;
  }
  iVar2 = vc_cons_allocated(iRam805f9818);
  if (iVar2 == 0) {
    printk(&UNK_8050cd18,iVar1 + 1);
    return;
  }
  iVar1 = *(int *)(iVar1 * 0x14 + -0x7fa066cc);
  if (*(char *)(iVar1 + 0x90) != '\0') {
    if (iRam805ef9dc == 0) {
      return;
    }
    if (*(char *)(iVar1 + 0x1a8) == '\0') {
      return;
    }
    if (iRam805ef500 < 0) {
      return;
    }
  }
  if (iRam805f9ff4 != 0) {
    mod_timer(_UNK_801fd75c,_UNK_805ca8c8 + iRam805f9ff4 * 100,&UNK_805ca8c8,iRam805f9ff4 * 0x19,
              param_4);
    uRam805f9ff8 = 1;
  }
  iRam805f9810 = 0;
  iVar2 = (**(code **)(*(int *)(iVar1 + 0x84) + 0x2c))(iVar1,0,param_1);
  if ((iVar2 != 0) ||
     (((iRam805ef9dc != 0 && (*(char *)(iVar1 + 0x1a8) != '\0')) && (-1 < iRam805ef500)))) {
    redraw_screen(iVar1,0);
  }
  if (pcRam805fa00c != (code *)0x0) {
    (*pcRam805fa00c)(0);
  }
  set_palette(iVar1);
  set_cursor(iVar1);
  vt_event_post(4,*(undefined2 *)(iVar1 + 0x5c));
  return;
}


```

## Function: `unblank_screen` (@ 801fd760)

```c

void unblank_screen(void)

{
  do_unblank_screen(0);
  return;
}


```

## Function: `screen_pos` (@ 801fff50)

```c

int screen_pos(int param_1,int param_2,int param_3)

{
  int iVar1;
  code *pcVar2;
  
  if (param_3 == 0) {
    return param_2 * 2 + *(int *)(param_1 + 0x70);
  }
  pcVar2 = *(code **)(*(int *)(param_1 + 0x84) + 0x5c);
  if (pcVar2 == (code *)0x0) {
    return param_2 * 2 + *(int *)(param_1 + 0x78);
  }
  iVar1 = (*pcVar2)();
  return iVar1;
}


```

## Function: `evdev_attach_client` (@ 802c27a0)

```c

void evdev_attach_client(int param_1,int param_2)

{
  int *piVar1;
  
  piVar1 = *(int **)(param_1 + 0x3c);
  *(int *)(param_2 + 0x14) = param_1 + 0x38;
  *(int **)(param_2 + 0x18) = piVar1;
  *piVar1 = param_2 + 0x14;
  *(int *)(param_1 + 0x3c) = param_2 + 0x14;
  return;
}


```

## Function: `evdev_fetch_next_event` (@ 802c27c0)

```c

bool evdev_fetch_next_event(int param_1,undefined4 *param_2)

{
  undefined4 uVar1;
  undefined4 uVar2;
  int iVar3;
  undefined4 uVar4;
  bool bVar5;
  
  disableIRQinterrupts();
  iVar3 = *(int *)(param_1 + 4);
  bVar5 = *(int *)(param_1 + 8) != iVar3;
  if (bVar5) {
    *(int *)(param_1 + 4) = iVar3 + 1;
    iVar3 = param_1 + iVar3 * 0x10;
    uVar1 = *(undefined4 *)(iVar3 + 0x28);
    uVar2 = *(undefined4 *)(iVar3 + 0x2c);
    uVar4 = *(undefined4 *)(iVar3 + 0x30);
    *param_2 = *(undefined4 *)(iVar3 + 0x24);
    param_2[1] = uVar1;
    param_2[2] = uVar2;
    param_2[3] = uVar4;
    *(uint *)(param_1 + 4) = *(int *)(param_1 + 0x20) - 1U & *(uint *)(param_1 + 4);
  }
  enableIRQinterrupts();
  return bVar5;
}


```

## Function: `evdev_poll` (@ 802c2820)

```c

uint evdev_poll(int param_1,undefined4 *param_2,undefined4 param_3,undefined4 param_4)

{
  uint uVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  
  iVar3 = *(int *)(param_1 + 0x68);
  iVar4 = *(int *)(iVar3 + 0x10);
  iVar2 = iVar4 + 0x2c;
  if ((param_2 != (undefined4 *)0x0) && ((code *)*param_2 != (code *)0x0 && iVar2 != 0)) {
    (*(code *)*param_2)(param_1,iVar2,param_2,iVar2,param_4);
  }
  if (*(char *)(iVar4 + 0x100) == '\0') {
    uVar1 = 0x18;
  }
  else {
    uVar1 = 0x104;
  }
  if (*(int *)(iVar3 + 8) != *(int *)(iVar3 + 4)) {
    uVar1 = uVar1 | 0x41;
  }
  return uVar1;
}


```

## Function: `evdev_handle_mt_request` (@ 802c2878)

```c

undefined4 evdev_handle_mt_request(int param_1,undefined4 param_2,int param_3)

{
  uint uVar1;
  uint uVar2;
  int extraout_r2;
  int extraout_r3;
  int iVar3;
  int extraout_r3_00;
  int iVar4;
  undefined4 uVar5;
  undefined8 uVar6;
  
  uVar6 = __get_user_4(param_3,param_2,param_3,*(undefined4 *)(param_1 + 0xec));
  if ((int)uVar6 == 0) {
    if (extraout_r2 - 0x30U < 0xc) {
      uVar2 = (int)((ulonglong)uVar6 >> 0x20) - 4U >> 2;
      iVar4 = 0;
      iVar3 = 0;
      do {
        param_3 = param_3 + 4;
        uVar1 = *(uint *)(param_1 + 0xf0);
        if (iVar3 < (int)*(uint *)(param_1 + 0xf0)) {
          uVar1 = uVar2;
        }
        if ((int)uVar1 <= iVar3) {
          return 0;
        }
        uVar6 = __put_user_4(param_3,uVar2,
                             *(undefined4 *)(extraout_r3 + (extraout_r2 - 0x30U) * 4 + iVar4),
                             iVar3 + 1);
        uVar2 = (uint)((ulonglong)uVar6 >> 0x20);
        iVar4 = iVar4 + 0x30;
        iVar3 = extraout_r3_00;
      } while ((int)uVar6 == 0);
      uVar5 = 0xfffffff2;
    }
    else {
      uVar5 = 0xffffffea;
    }
  }
  else {
    uVar5 = 0xfffffff2;
  }
  return uVar5;
}


```

## Function: `evdev_install_chrdev` (@ 802c2910)

```c

undefined4 evdev_install_chrdev(int param_1)

{
  *(int *)(*(int *)(param_1 + 4) * 4 + -0x7fa03078) = param_1;
  return 0;
}


```

## Function: `evdev_fasync` (@ 802c2928)

```c

void evdev_fasync(void)

{
  fasync_helper();
  return;
}


```

## Function: `evdev_mark_dead` (@ 802c293c)

```c

void evdev_mark_dead(int param_1)

{
  mutex_lock(param_1 + 0x40);
  *(undefined1 *)(param_1 + 0x100) = 0;
  mutex_unlock(param_1 + 0x40);
  return;
}


```

## Function: `evdev_remove_chrdev` (@ 802c2964)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void evdev_remove_chrdev(int param_1)

{
  undefined4 uVar1;
  
  uVar1 = _UNK_802c2998;
  mutex_lock(_UNK_802c2998);
  *(undefined4 *)(*(int *)(param_1 + 4) * 4 + -0x7fa03078) = 0;
  mutex_unlock(uVar1);
  return;
}


```

## Function: `evdev_free` (@ 802c299c)

```c

void evdev_free(int param_1)

{
  if (*(int *)(param_1 + -0x3c) != 0) {
    put_device(*(int *)(param_1 + -0x3c) + 0x198);
  }
  kfree(param_1 + -0x50);
  return;
}


```

## Function: `evdev_detach_client` (@ 802c29c4)

```c

void evdev_detach_client(undefined4 param_1,int param_2)

{
  int iVar1;
  int *piVar2;
  
  piVar2 = *(int **)(param_2 + 0x18);
  iVar1 = *(int *)(param_2 + 0x14);
  *(int **)(iVar1 + 4) = piVar2;
  *piVar2 = iVar1;
  *(undefined4 *)(param_2 + 0x18) = 0x200200;
  synchronize_sched();
  return;
}


```

## Function: `evdev_ungrab` (@ 802c29ec)

```c

undefined4 evdev_ungrab(int param_1,int param_2)

{
  if (*(int *)(param_1 + 0x34) == param_2) {
    *(undefined4 *)(param_1 + 0x34) = 0;
    synchronize_sched();
    input_release_device(param_1 + 8);
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `evdev_close_device` (@ 802c2a24)

```c

void evdev_close_device(int *param_1)

{
  int iVar1;
  
  mutex_lock(param_1 + 0x10);
  if ((char)param_1[0x40] != '\0') {
    iVar1 = *param_1;
    *param_1 = iVar1 + -1;
    if (iVar1 + -1 == 0) {
      input_close_device(param_1 + 2);
    }
  }
  mutex_unlock(param_1 + 0x10);
  return;
}


```

## Function: `evdev_release` (@ 802c2a6c)

```c

undefined4 evdev_release(undefined4 param_1,int param_2)

{
  int iVar1;
  int iVar2;
  
  iVar2 = *(int *)(param_2 + 0x68);
  iVar1 = *(int *)(iVar2 + 0x10);
  mutex_lock(iVar1 + 0x40);
  if (*(int *)(iVar1 + 0x34) == iVar2) {
    evdev_ungrab(iVar1);
  }
  mutex_unlock(iVar1 + 0x40);
  evdev_detach_client(iVar1,iVar2);
  kfree(iVar2);
  evdev_close_device(iVar1);
  put_device(iVar1 + 0x50);
  return 0;
}


```

## Function: `evdev_flush` (@ 802c2acc)

```c

int evdev_flush(int param_1)

{
  int iVar1;
  int iVar2;
  
  iVar2 = *(int *)(*(int *)(param_1 + 0x68) + 0x10);
  iVar1 = mutex_lock_interruptible(iVar2 + 0x40);
  if (iVar1 == 0) {
    if (*(char *)(iVar2 + 0x100) == '\0') {
      iVar1 = -0x13;
    }
    else {
      iVar1 = input_flush_device(iVar2 + 8,param_1);
    }
    mutex_unlock(iVar2 + 0x40);
    return iVar1;
  }
  return iVar1;
}


```

## Function: `evdev_compute_buffer_size` (@ 802c2b24)

```c

int evdev_compute_buffer_size(int param_1)

{
  uint uVar1;
  
  uVar1 = *(int *)(param_1 + 0xa8) << 3;
  if (uVar1 < 0x40) {
    uVar1 = 0x40;
  }
  return 1 << (0x20U - LZCOUNT(uVar1 - 1) & 0xff);
}


```

## Function: `evdev_open_device` (@ 802c2b4c)

```c

int evdev_open_device(int *param_1)

{
  int iVar1;
  int iVar2;
  
  iVar1 = mutex_lock_interruptible(param_1 + 0x10);
  if (iVar1 == 0) {
    if ((char)param_1[0x40] == '\0') {
      iVar1 = -0x13;
    }
    else {
      iVar2 = *param_1;
      *param_1 = iVar2 + 1;
      if ((iVar2 == 0) && (iVar1 = input_open_device(param_1 + 2), iVar1 != 0)) {
        *param_1 = *param_1 + -1;
      }
    }
    mutex_unlock(param_1 + 0x10);
  }
  return iVar1;
}


```

## Function: `evdev_open` (@ 802c2bb4)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int evdev_open(int param_1,int param_2)

{
  int iVar1;
  int iVar2;
  int iVar3;
  
  iVar3 = (*(uint *)(param_1 + 0x24) & 0xfffff) - 0x40;
  if (0x1f < iVar3) {
    return -0x13;
  }
  iVar1 = mutex_lock_interruptible(_UNK_802c2cb0);
  if (iVar1 != 0) {
    return iVar1;
  }
  iVar3 = *(int *)(iVar3 * 4 + -0x7fa03078);
  if (iVar3 == 0) {
    mutex_unlock(_UNK_802c2cb0);
    return -0x13;
  }
  get_device(iVar3 + 0x50);
  mutex_unlock(_UNK_802c2cb0);
  iVar1 = evdev_compute_buffer_size(*(undefined4 *)(iVar3 + 0x14));
  iVar2 = __kmalloc(iVar1 * 0x10 + 0x24,0x80d0);
  if (iVar2 == 0) {
    iVar1 = -0xc;
  }
  else {
    *(int *)(iVar2 + 0x20) = iVar1;
    *(int *)(iVar2 + 0x10) = iVar3;
    evdev_attach_client(iVar3,iVar2);
    iVar1 = evdev_open_device(iVar3);
    if (iVar1 == 0) {
      *(int *)(param_2 + 0x68) = iVar2;
      nonseekable_open(param_1,param_2);
      return 0;
    }
    evdev_detach_client(iVar3,iVar2);
    kfree(iVar2);
  }
  put_device(iVar3 + 0x50);
  return iVar1;
}


```

## Function: `evdev_grab` (@ 802c2cb4)

```c

int evdev_grab(int param_1,undefined4 param_2)

{
  int iVar1;
  
  if (*(int *)(param_1 + 0x34) != 0) {
    return -0x10;
  }
  iVar1 = input_grab_device(param_1 + 8);
  if (iVar1 != 0) {
    return iVar1;
  }
  *(undefined4 *)(param_1 + 0x34) = param_2;
  return 0;
}


```

## Function: `evdev_handle_get_keycode` (@ 802c2f1c)

```c

int evdev_handle_get_keycode(undefined4 param_1,uint param_2)

{
  int iVar1;
  int iVar2;
  uint uVar3;
  uint uVar4;
  uint uVar5;
  undefined8 uVar6;
  undefined4 uStack_38;
  undefined4 uStack_34;
  undefined4 uStack_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;
  undefined4 uStack_24;
  undefined4 uStack_20;
  undefined4 uStack_1c;
  undefined4 uStack_18;
  undefined4 uStack_14;
  
  uStack_34 = 0;
  uStack_30 = 0;
  uStack_2c = 0;
  uStack_28 = 0;
  uStack_24 = 0;
  uStack_20 = 0;
  uStack_1c = 0;
  uStack_18 = 0;
  uStack_14 = 0;
  uStack_38 = 0x400;
  uVar5 = *(uint *)(((uint)&uStack_38 & 0xffffe000) + 8);
  uVar3 = param_2 + 4;
  uVar4 = uVar3;
  if (param_2 < 0xfffffffc) {
    uVar4 = uVar3 - (uVar5 + 1);
  }
  if (param_2 < 0xfffffffc && uVar3 <= uVar5) {
    uVar5 = 0;
  }
  if (uVar5 == 0) {
    iVar1 = __copy_from_user(&uStack_30,param_2,4);
    if (iVar1 == 0) {
      uVar6 = input_get_keycode(param_1,&uStack_38);
      iVar1 = (int)uVar6;
      if (iVar1 == 0) {
        iVar2 = __put_user_4(param_2 + 4,(int)((ulonglong)uVar6 >> 0x20),uStack_34);
        iVar1 = 0;
        if (iVar2 != 0) {
          iVar1 = -0xe;
        }
      }
    }
    else {
      iVar1 = -0xe;
    }
  }
  else {
    __memzero(&uStack_30,4,uVar4);
    iVar1 = -0xe;
  }
  return iVar1;
}


```

## Function: `evdev_handle_get_keycode_v2` (@ 802c2fe8)

```c

int evdev_handle_get_keycode_v2(undefined4 param_1,uint param_2)

{
  int iVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  undefined1 auStack_38 [44];
  
  uVar4 = *(uint *)(((uint)auStack_38 & 0xffffe000) + 8);
  uVar2 = param_2 + 0x28;
  uVar3 = uVar2;
  if (param_2 < 0xffffffd8) {
    uVar3 = uVar2 - (uVar4 + 1);
  }
  if (param_2 < 0xffffffd8 && uVar2 <= uVar4) {
    uVar4 = 0;
  }
  if (uVar4 == 0) {
    iVar1 = __copy_from_user(auStack_38,param_2,0x28);
    if (iVar1 == 0) {
      iVar1 = input_get_keycode(param_1,auStack_38);
      if (iVar1 == 0) {
        uVar3 = *(uint *)(((uint)auStack_38 & 0xffffe000) + 8);
        if (param_2 < 0xffffffd8 && param_2 + 0x28 <= uVar3) {
          uVar3 = 0;
        }
        if (uVar3 == 0) {
          iVar1 = __copy_to_user(param_2,auStack_38,0x28);
          if (iVar1 == 0) {
            iVar1 = 0;
          }
          else {
            iVar1 = -0xe;
          }
        }
        else {
          iVar1 = -0xe;
        }
      }
    }
    else {
      iVar1 = -0xe;
    }
  }
  else {
    __memzero(auStack_38,0x28,uVar3);
    iVar1 = -0xe;
  }
  return iVar1;
}


```

## Function: `evdev_handle_set_keycode` (@ 802c30b4)

```c

undefined4 evdev_handle_set_keycode(undefined4 param_1,uint param_2)

{
  int iVar1;
  undefined4 uVar2;
  uint uVar3;
  uint uVar4;
  uint uVar5;
  undefined4 uStack_38;
  undefined4 uStack_34;
  undefined4 uStack_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;
  undefined4 uStack_24;
  undefined4 uStack_20;
  undefined4 uStack_1c;
  undefined4 uStack_18;
  undefined4 uStack_14;
  
  uStack_34 = 0;
  uStack_30 = 0;
  uStack_2c = 0;
  uStack_28 = 0;
  uStack_24 = 0;
  uStack_20 = 0;
  uStack_1c = 0;
  uStack_18 = 0;
  uStack_14 = 0;
  uStack_38 = 0x400;
  uVar5 = *(uint *)(((uint)&uStack_38 & 0xffffe000) + 8);
  uVar3 = param_2 + 4;
  uVar4 = uVar3;
  if (param_2 < 0xfffffffc) {
    uVar4 = uVar3 - (uVar5 + 1);
  }
  if (param_2 < 0xfffffffc && uVar3 <= uVar5) {
    uVar5 = 0;
  }
  if (uVar5 == 0) {
    iVar1 = __copy_from_user(&uStack_30,param_2,4);
    if (iVar1 == 0) {
      iVar1 = __get_user_4(param_2 + 4);
      if (iVar1 == 0) {
        uVar2 = input_set_keycode(param_1,&uStack_38);
      }
      else {
        uVar2 = 0xfffffff2;
      }
    }
    else {
      uVar2 = 0xfffffff2;
    }
  }
  else {
    __memzero(&uStack_30,4,uVar4);
    uVar2 = 0xfffffff2;
  }
  return uVar2;
}


```

## Function: `evdev_handle_set_keycode_v2` (@ 802c3180)

```c

undefined4 evdev_handle_set_keycode_v2(undefined4 param_1,uint param_2)

{
  int iVar1;
  undefined4 uVar2;
  uint uVar3;
  uint uVar4;
  uint uVar5;
  undefined1 uStack_30;
  byte bStack_2f;
  
  uVar5 = *(uint *)(((uint)&uStack_30 & 0xffffe000) + 8);
  uVar3 = param_2 + 0x28;
  uVar4 = uVar3;
  if (param_2 < 0xffffffd8) {
    uVar4 = uVar3 - (uVar5 + 1);
  }
  if (param_2 < 0xffffffd8 && uVar3 <= uVar5) {
    uVar5 = 0;
  }
  if (uVar5 == 0) {
    iVar1 = __copy_from_user(&uStack_30,param_2,0x28);
    if (iVar1 == 0) {
      if (bStack_2f < 0x21) {
        uVar2 = input_set_keycode(param_1,&uStack_30);
      }
      else {
        uVar2 = 0xffffffea;
      }
    }
    else {
      uVar2 = 0xfffffff2;
    }
  }
  else {
    __memzero(&uStack_30,0x28,uVar4);
    uVar2 = 0xfffffff2;
  }
  return uVar2;
}


```

## Function: `evdev_do_ioctl` (@ 802c320c)

```c

undefined4 evdev_do_ioctl(int param_1,undefined *param_2,uint param_3,undefined4 param_4)

{
  uint uVar1;
  undefined4 uVar2;
  undefined4 extraout_r2;
  undefined4 extraout_r3;
  uint uVar3;
  int iVar4;
  uint uVar5;
  int iVar6;
  undefined4 *puVar7;
  undefined8 uVar8;
  undefined4 auStack_68 [2];
  uint uStack_60;
  undefined1 auStack_5c [2];
  undefined2 uStack_5a;
  undefined4 uStack_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;
  undefined4 uStack_24;
  undefined4 uStack_20;
  undefined4 uStack_1c;
  
  iVar6 = *(int *)(param_1 + 0x68);
  iVar4 = *(int *)(iVar6 + 0x10);
  puVar7 = *(undefined4 **)(iVar4 + 0x14);
  if (param_2 == (undefined *)0x40284504) {
    uVar2 = evdev_handle_set_keycode_v2(puVar7,param_3);
    return uVar2;
  }
  if (param_2 < (undefined *)0x40284505) {
    if (param_2 == (undefined *)0x400445a0) {
      uVar3 = *(uint *)(((uint)auStack_68 & 0xffffe000) + 8);
      uVar5 = param_3 + 4;
      uVar1 = uVar5;
      if (param_3 < 0xfffffffc) {
        uVar1 = uVar5 - (uVar3 + 1);
      }
      if (param_3 < 0xfffffffc && uVar5 <= uVar3) {
        uVar3 = 0;
      }
      if (uVar3 != 0) {
        __memzero(&uStack_60,4,uVar1);
        return 0xfffffff2;
      }
      iVar4 = __copy_from_user(&uStack_60,param_3,4);
      if (iVar4 != 0) {
        return 0xfffffff2;
      }
      if (uStack_60 < 2) {
        *(uint *)(iVar6 + 0x1c) = uStack_60;
        return 0;
      }
      return 0xffffffea;
    }
    if (param_2 < (undefined *)0x400445a1) {
      if (param_2 == (undefined *)0x40044581) {
        uVar2 = input_ff_erase(puVar7,param_3,param_1);
        return uVar2;
      }
      if (param_2 == (undefined *)0x40044590) {
        if (param_3 != 0) {
          uVar2 = evdev_grab(iVar4,iVar6);
          return uVar2;
        }
        uVar2 = evdev_ungrab(iVar4,iVar6);
        return uVar2;
      }
    }
    else {
      if (param_2 == (undefined *)0x40084503) {
        if ((puVar7[6] & 0x100000) == 0) {
          return 0xffffffda;
        }
        iVar6 = __get_user_4(param_3);
        if (iVar6 == 0) {
          iVar6 = __get_user_4(param_3 + 4);
          if (iVar6 == 0) {
            input_inject_event(iVar4 + 8,0x14,0);
            input_inject_event(iVar4 + 8,0x14,1,extraout_r2);
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xfffffff2;
      }
      if (param_2 == (undefined *)0x40084504) {
        uVar2 = evdev_handle_set_keycode(puVar7,param_3);
        return uVar2;
      }
    }
  }
  else {
    if (param_2 == &UNK_80084502) {
      uVar1 = *(uint *)(((uint)auStack_68 & 0xffffe000) + 8);
      if (param_3 < 0xfffffff8 && param_3 + 8 <= uVar1) {
        uVar1 = 0;
      }
      if (uVar1 == 0) {
        iVar4 = __copy_to_user(param_3,puVar7 + 3,8);
        if (iVar4 == 0) {
          return 0;
        }
        return 0xfffffff2;
      }
      return 0xfffffff2;
    }
    if (&UNK_80084502 < param_2) {
      if (param_2 == &UNK_80084504) {
        uVar2 = evdev_handle_get_keycode(puVar7,param_3);
        return uVar2;
      }
      if (param_2 < &UNK_80084504) {
        if ((puVar7[6] & 0x100000) == 0) {
          return 0xffffffda;
        }
        uVar8 = __put_user_4(param_3,param_2,puVar7[0x39]);
        if ((int)uVar8 == 0) {
          iVar4 = __put_user_4(param_3 + 4,(int)((ulonglong)uVar8 >> 0x20),puVar7[0x3a]);
          if (iVar4 == 0) {
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xfffffff2;
      }
      if (param_2 == &UNK_80284504) {
        uVar2 = evdev_handle_get_keycode_v2(puVar7,param_3);
        return uVar2;
      }
    }
    else {
      if (param_2 == &UNK_80044501) {
        uVar2 = __put_user_4(param_3,&UNK_80044501,0x10000);
        return uVar2;
      }
      if (param_2 == &UNK_80044584) {
        if ((puVar7[6] & 0x200000) == 0) {
          uVar2 = 0;
        }
        else {
          uVar2 = *(undefined4 *)(puVar7[0x30] + 0x38);
        }
        iVar4 = __put_user_4(param_3,&UNK_80044584,uVar2);
        if (iVar4 == 0) {
          return 0;
        }
        return 0xfffffff2;
      }
    }
  }
  uVar5 = ((uint)param_2 & 0x3fffffff) >> 0x10;
  uVar1 = (uint)param_2 & 0xc000ffff;
  auStack_68[0] = param_4;
  if (uVar1 == 0x80004509) {
    uVar2 = bits_to_user(puVar7 + 5,0x1f,uVar5,param_3);
    return uVar2;
  }
  if (uVar1 < 0x8000450a) {
    if (uVar1 == 0x80004506) {
      uVar2 = str_to_user(*puVar7,uVar5,param_3);
      return uVar2;
    }
    if (uVar1 < 0x80004507) {
      if (uVar1 == 0x40004580) {
        iVar4 = input_ff_effect_from_user(param_3,uVar5,auStack_5c);
        if (iVar4 != 0) {
          return 0xfffffff2;
        }
        uVar8 = input_ff_upload(puVar7,auStack_5c,param_1);
        iVar4 = __put_user_2(param_3 + 2,(int)((ulonglong)uVar8 >> 0x20),uStack_5a,(int)uVar8);
        if (iVar4 == 0) {
          return extraout_r3;
        }
        return 0xfffffff2;
      }
    }
    else {
      if (uVar1 == 0x80004507) {
        uVar2 = str_to_user(puVar7[1],uVar5,param_3);
        return uVar2;
      }
      if (uVar1 == 0x80004508) {
        uVar2 = str_to_user(puVar7[2],uVar5,param_3);
        return uVar2;
      }
    }
  }
  else {
    if (uVar1 == 0x80004519) {
      uVar2 = bits_to_user(puVar7 + 0x58,0xf,uVar5,param_3);
      return uVar2;
    }
    if (uVar1 < 0x8000451a) {
      if (uVar1 == 0x8000450a) {
        uVar2 = evdev_handle_mt_request(puVar7,uVar5,param_3);
        return uVar2;
      }
      if (uVar1 == 0x80004518) {
        uVar2 = bits_to_user(puVar7 + 0x40,0x2ff,uVar5,param_3);
        return uVar2;
      }
    }
    else {
      if (uVar1 == 0x8000451a) {
        uVar2 = bits_to_user(puVar7 + 0x59,7,uVar5,param_3);
        return uVar2;
      }
      if (uVar1 == 0x8000451b) {
        uVar2 = bits_to_user(puVar7 + 0x5a,0xf,uVar5,param_3);
        return uVar2;
      }
    }
  }
  if (((uint)param_2 & 0xffff) >> 8 == 0x45) {
    if ((uint)param_2 >> 0x1e == 2) {
      if (((uint)param_2 & 0xe0) == 0x20) {
        uVar2 = handle_eviocgbit(puVar7,(uint)param_2 & 0x1f,uVar5,param_3);
      }
      else if (((uint)param_2 & 0xc0) == 0x40) {
        if (puVar7[0x3f] == 0) {
          uVar2 = 0xffffffea;
        }
        else {
          puVar7 = (undefined4 *)(((uint)param_2 & 0x3f) * 0x18 + puVar7[0x3f]);
          uStack_30 = *puVar7;
          uStack_2c = puVar7[1];
          uStack_28 = puVar7[2];
          uStack_24 = puVar7[3];
          uStack_20 = puVar7[4];
          uStack_1c = puVar7[5];
          if (0x17 < uVar5) {
            uVar5 = 0x18;
          }
          uVar1 = *(uint *)(((uint)auStack_68 & 0xffffe000) + 8);
          if (!CARRY4(param_3,uVar5) && param_3 + uVar5 <= uVar1) {
            uVar1 = 0;
          }
          if (uVar1 == 0) {
            uVar5 = __copy_to_user(param_3,&uStack_30);
          }
          if (uVar5 == 0) {
            uVar2 = 0;
          }
          else {
            uVar2 = 0xfffffff2;
          }
        }
      }
      else {
        uVar2 = 0xffffffea;
      }
    }
    else if ((uint)param_2 >> 0x1e == 1) {
      if (((uint)param_2 & 0xc0) == 0xc0) {
        if (puVar7[0x3f] == 0) {
          uVar2 = 0xffffffea;
        }
        else {
          uVar1 = uVar5;
          if (0x17 < uVar5) {
            uVar1 = 0x18;
          }
          uVar3 = *(uint *)(((uint)auStack_68 & 0xffffe000) + 8);
          if (!CARRY4(param_3,uVar1) && param_3 + uVar1 <= uVar3) {
            uVar3 = 0;
          }
          if (uVar3 == 0) {
            iVar4 = __copy_from_user(&uStack_30,param_3);
            if (iVar4 != 0) {
              return 0xfffffff2;
            }
          }
          else if (uVar1 != 0) {
            __memzero(&uStack_30,uVar1);
            return 0xfffffff2;
          }
          if (uVar5 < 0x18) {
            uStack_1c = 0;
          }
          if (((uint)param_2 & 0x3f) == 0x2f) {
            uVar2 = 0xffffffea;
          }
          else {
            disableIRQinterrupts();
            puVar7 = (undefined4 *)(puVar7[0x3f] + ((uint)param_2 & 0x3f) * 0x18);
            *puVar7 = uStack_30;
            puVar7[1] = uStack_2c;
            puVar7[2] = uStack_28;
            puVar7[3] = uStack_24;
            puVar7[4] = uStack_20;
            puVar7[5] = uStack_1c;
            enableIRQinterrupts();
            uVar2 = 0;
          }
        }
      }
      else {
        uVar2 = 0xffffffea;
      }
    }
    else {
      uVar2 = 0xffffffea;
    }
  }
  else {
    uVar2 = 0xffffffea;
  }
  return uVar2;
}


```

## Function: `evdev_ioctl_handler` (@ 802c3954)

```c

int evdev_ioctl_handler(int param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  int iVar2;
  int iVar3;
  undefined4 uVar4;
  
  iVar2 = *(int *)(*(int *)(param_1 + 0x68) + 0x10);
  iVar3 = iVar2 + 0x40;
  uVar4 = param_4;
  iVar1 = mutex_lock_interruptible(iVar3);
  if (iVar1 == 0) {
    if (*(char *)(iVar2 + 0x100) == '\0') {
      iVar1 = -0x13;
    }
    else {
      iVar1 = evdev_do_ioctl(param_1,param_2,param_3,param_4,uVar4);
    }
    mutex_unlock(iVar3);
    return iVar1;
  }
  return iVar1;
}


```

## Function: `evdev_ioctl` (@ 802c39c0)

```c

void evdev_ioctl(void)

{
  evdev_ioctl_handler();
  return;
}


```

## Function: `evdev_write` (@ 802c39d0)

```c

uint evdev_write(int param_1,int param_2,uint param_3)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  int iVar4;
  undefined1 auStack_30 [8];
  undefined2 uStack_28;
  undefined2 uStack_26;
  undefined4 uStack_24;
  
  iVar4 = *(int *)(*(int *)(param_1 + 0x68) + 0x10);
  if (param_3 < 0x10) {
    uVar2 = 0xffffffea;
  }
  else {
    uVar2 = mutex_lock_interruptible(iVar4 + 0x40);
    if (uVar2 == 0) {
      if (*(char *)(iVar4 + 0x100) == '\0') {
        uVar2 = 0xffffffed;
      }
      else {
        uVar1 = 0x10;
        do {
          uVar2 = uVar1;
          iVar3 = input_event_from_user(param_2 + (uVar2 - 0x10),auStack_30);
          if (iVar3 != 0) {
            uVar2 = 0xfffffff2;
            break;
          }
          input_inject_event(iVar4 + 8,uStack_28,uStack_26,uStack_24);
          uVar1 = uVar2 + 0x10;
        } while (uVar2 + 0x10 <= param_3);
      }
      mutex_unlock(iVar4 + 0x40);
    }
  }
  return uVar2;
}


```

## Function: `evdev_read` (@ 802c3a7c)

```c

int evdev_read(int param_1,int param_2,uint param_3)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  int iVar4;
  int iVar5;
  undefined1 auStack_50 [4];
  undefined4 uStack_4c;
  undefined4 uStack_48;
  code *pcStack_44;
  undefined4 *****pppppuStack_40;
  undefined4 *****pppppuStack_3c;
  undefined1 auStack_38 [20];
  
  iVar4 = *(int *)(param_1 + 0x68);
  iVar3 = *(int *)(iVar4 + 0x10);
  if (param_3 < 0x10) {
    iVar3 = -0x16;
  }
  else {
    if ((*(uint *)(param_1 + 0x18) & 0x800) == 0) {
      if (*(int *)(iVar4 + 8) == *(int *)(iVar4 + 4)) {
        if (*(char *)(iVar3 + 0x100) == '\0') {
          return -0x13;
        }
        uStack_4c = 0;
        uStack_48 = *(undefined4 *)(((uint)auStack_50 & 0xffffe000) + 0xc);
        pcStack_44 = autoremove_wake_function;
        pppppuStack_40 = &pppppuStack_40;
        iVar5 = iVar3 + 0x2c;
        pppppuStack_3c = pppppuStack_40;
        while ((prepare_to_wait(iVar5,&uStack_4c,1), *(int *)(iVar4 + 8) == *(int *)(iVar4 + 4) &&
               (*(char *)(iVar3 + 0x100) != '\0'))) {
          if ((**(uint **)(*(int *)(((uint)auStack_50 & 0xffffe000) + 0xc) + 4) & 1) != 0) {
            finish_wait(iVar5,&uStack_4c);
            return -0x200;
          }
          schedule();
        }
        finish_wait(iVar5,&uStack_4c);
      }
      if (*(char *)(iVar3 + 0x100) == '\0') {
        return -0x13;
      }
    }
    else if (*(char *)(iVar3 + 0x100) == '\0') {
      return -0x13;
    }
    iVar5 = 0;
    do {
      iVar1 = evdev_fetch_next_event(iVar4,auStack_38);
      iVar3 = iVar5;
      if (iVar1 == 0) break;
      iVar3 = input_event_to_user(param_2 + iVar5,auStack_38);
      if (iVar3 != 0) {
        return -0xe;
      }
      iVar3 = iVar5 + 0x10;
      uVar2 = iVar5 + 0x20;
      iVar5 = iVar3;
    } while (uVar2 <= param_3);
    if (iVar3 == 0) {
      if ((*(uint *)(param_1 + 0x18) & 0x800) == 0) {
        iVar3 = 0;
      }
      else {
        iVar3 = -0xb;
      }
    }
  }
  return iVar3;
}


```

## Function: `evdev_hangup` (@ 802c3c20)

```c

void evdev_hangup(int param_1)

{
  int *piVar1;
  
  for (piVar1 = *(int **)(param_1 + 0x38); (int *)(param_1 + 0x38) != piVar1;
      piVar1 = (int *)*piVar1) {
    kill_fasync(piVar1 + -2,0x1d,0x20006);
  }
  __wake_up(param_1 + 0x2c,1,1,0);
  return;
}


```

## Function: `evdev_cleanup` (@ 802c3c80)

```c

void evdev_cleanup(int *param_1)

{
  evdev_mark_dead();
  evdev_hangup(param_1);
  evdev_remove_chrdev(param_1);
  if (*param_1 == 0) {
    return;
  }
  input_flush_device(param_1 + 2,0);
  input_close_device(param_1 + 2);
  return;
}


```

## Function: `evdev_disconnect` (@ 802c3cc4)

```c

void evdev_disconnect(int *param_1)

{
  int iVar1;
  int iVar2;
  
  iVar2 = *param_1;
  iVar1 = iVar2 + 0x50;
  device_del(iVar1);
  evdev_cleanup(iVar2);
  input_unregister_handle(param_1);
  put_device(iVar1);
  return;
}


```

## Function: `evdev_connect` (@ 802c3cf8)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int evdev_connect(undefined4 param_1,int param_2)

{
  undefined4 uVar1;
  int iVar2;
  int iVar3;
  int *piVar4;
  int iVar5;
  int iVar6;
  
  if (iRam805fcf88 == 0) {
    iVar5 = 0;
code_r0x802c3d60:
    if (iRam805f654c == 0) {
      iVar2 = 0x10;
    }
    else {
      iVar2 = kmem_cache_alloc(iRam805f654c,0x80d0);
      if (iVar2 == 0) {
        return -0xc;
      }
    }
    *(int *)(iVar2 + 0x38) = iVar2 + 0x38;
    *(int *)(iVar2 + 0x3c) = iVar2 + 0x38;
    uVar1 = _UNK_802c3eb8;
    __mutex_init(iVar2 + 0x40,&UNK_8052aaec,_UNK_802c3eb8);
    __init_waitqueue_head(iVar2 + 0x2c,&UNK_8052aafc,uVar1);
    iVar6 = iVar2 + 0x50;
    dev_set_name(iVar6,&UNK_8052ab0c,iVar5);
    *(undefined1 *)(iVar2 + 0x100) = 1;
    *(int *)(iVar2 + 4) = iVar5;
    if (param_2 == 0) {
      iVar3 = 0;
    }
    else {
      iVar3 = get_device(param_2 + 0x198);
      iVar3 = iVar3 + -0x198;
    }
    *(int *)(iVar2 + 0x14) = iVar3;
    iVar3 = *(int *)(iVar2 + 0x7c);
    if (iVar3 == 0) {
      iVar3 = *(int *)(iVar2 + 0x58);
    }
    *(int *)(iVar2 + 0x10) = iVar3;
    *(undefined4 *)(iVar2 + 0x18) = param_1;
    *(int *)(iVar2 + 8) = iVar2;
    *(uint *)(iVar2 + 0xd4) = iVar5 + 0x40U | 0xd00000;
    *(undefined **)(iVar2 + 0xf4) = &UNK_805e558c;
    *(int *)(iVar2 + 0x50) = param_2 + 0x198;
    *(code **)(iVar2 + 0xfc) = evdev_free;
    device_initialize(iVar6);
    iVar5 = input_register_handle(iVar2 + 8);
    if (iVar5 == 0) {
      iVar5 = evdev_install_chrdev(iVar2);
      if (iVar5 == 0) {
        iVar5 = device_add(iVar6);
        if (iVar5 == 0) {
          return 0;
        }
        evdev_cleanup(iVar2);
      }
      input_unregister_handle(iVar2 + 8);
    }
    put_device(iVar6);
    return iVar5;
  }
  piVar4 = (int *)0x805fcf88;
  iVar5 = 1;
  do {
    piVar4 = piVar4 + 1;
    if (*piVar4 == 0) {
      if (iVar5 != 0x20) goto code_r0x802c3d60;
      break;
    }
    iVar5 = iVar5 + 1;
  } while (iVar5 != 0x20);
  printk(&UNK_8052aac4);
  return -0x17;
}


```

## Function: `evdev_pass_event` (@ 802c3ebc)

```c

void evdev_pass_event(uint *param_1,uint *param_2,undefined4 param_3,undefined4 param_4,
                     undefined4 param_5,undefined4 param_6)

{
  uint uVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  uint uStack_18;
  uint uStack_14;
  
  if (param_1[7] != 1) {
    param_4 = param_6;
    param_3 = param_5;
  }
  ns_to_timeval(&uStack_18,param_6,param_3,param_4);
  *param_2 = uStack_18;
  param_2[1] = uStack_14;
  uVar4 = *param_1;
  *param_1 = uVar4 + 1;
  uVar1 = param_2[1];
  uVar2 = param_2[2];
  uVar3 = param_2[3];
  param_1[uVar4 * 4 + 9] = *param_2;
  param_1[uVar4 * 4 + 10] = uVar1;
  param_1[uVar4 * 4 + 0xb] = uVar2;
  param_1[uVar4 * 4 + 0xc] = uVar3;
  uVar1 = param_1[8] - 1 & uVar4 + 1;
  *param_1 = uVar1;
  if (uVar1 == param_1[1]) {
    uVar3 = param_1[8] - 1 & uVar1 - 2;
    param_1[1] = uVar3;
    uVar2 = param_2[1];
    param_1[uVar3 * 4 + 9] = *param_2;
    param_1[uVar3 * 4 + 10] = uVar2;
    *(undefined2 *)(param_1 + uVar3 * 4 + 0xb) = 0;
    *(undefined2 *)((int)param_1 + uVar3 * 0x10 + 0x2e) = 3;
    param_1[uVar3 * 4 + 0xc] = 0;
    param_1[2] = uVar3;
  }
  if (param_2[2] == 0) {
    param_1[2] = uVar1;
    kill_fasync(param_1 + 3,0x1d,0x20001);
  }
  return;
}


```

## Function: `evdev_event` (@ 802c3f90)

```c

void evdev_event(int *param_1,int param_2,int param_3,undefined4 param_4)

{
  uint uVar1;
  int iVar2;
  int iVar3;
  int *piVar4;
  int iVar5;
  uint uStack_48;
  int iStack_44;
  int iStack_3c;
  undefined1 auStack_38 [8];
  undefined2 uStack_30;
  undefined2 uStack_2e;
  undefined4 uStack_2c;
  
  iVar5 = *param_1;
  ktime_get(&uStack_48);
  iVar2 = iStack_44;
  uVar1 = uStack_48;
  ktime_get_monotonic_offset(&uStack_48);
  iVar3 = iVar2 - (iStack_44 + (uint)(uVar1 < uStack_48));
  uStack_30 = (undefined2)param_2;
  uStack_2e = (undefined2)param_3;
  uStack_2c = param_4;
  if (*(int *)(iVar5 + 0x34) == 0) {
    for (piVar4 = *(int **)(iVar5 + 0x38); iStack_3c = (int)piVar4, (int *)(iVar5 + 0x38) != piVar4;
        piVar4 = (int *)*piVar4) {
      evdev_pass_event(piVar4 + -5,auStack_38,uVar1,iVar2,uVar1 - uStack_48,iVar3);
    }
  }
  else {
    evdev_pass_event(*(int *)(iVar5 + 0x34),auStack_38,uVar1,iVar2,uVar1 - uStack_48,iVar3);
  }
  if (param_2 == 0 && param_3 == 0) {
    __wake_up(iVar5 + 0x2c,1,1,0);
  }
  return;
}


```

## Function: `ark_disp_is_logo_hide` (@ 802d83d8)

```c

undefined4 ark_disp_is_logo_hide(void)

{
  return uRam805fd088;
}


```

## Function: `ark_disp_open` (@ 802d83e8)

```c

undefined4 ark_disp_open(undefined4 param_1,int param_2)

{
  *(int *)(param_2 + 0x68) = *(int *)(param_2 + 0x68) + -4;
  return 0;
}


```

## Function: `ark_disp_write_proc` (@ 802d83fc)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int ark_disp_write_proc(undefined4 param_1,undefined4 param_2,int param_3,int param_4)

{
  undefined *puVar1;
  int iVar2;
  undefined *puVar3;
  undefined4 uVar4;
  undefined *puVar5;
  int iVar6;
  undefined *puVar7;
  int iVar8;
  uint uStack_e8;
  undefined4 uStack_e4;
  undefined4 uStack_e0;
  undefined4 uStack_dc;
  uint uStack_d8;
  undefined4 uStack_d4;
  undefined4 uStack_d0;
  uint uStack_cc;
  uint uStack_c8;
  uint uStack_c4;
  uint uStack_c0;
  uint uStack_bc;
  uint uStack_b8;
  uint uStack_b4;
  uint uStack_b0;
  uint uStack_ac;
  uint uStack_a8;
  uint uStack_9c;
  undefined4 uStack_98;
  undefined4 uStack_94;
  undefined4 uStack_90;
  uint uStack_8c;
  undefined4 uStack_88;
  undefined4 uStack_84;
  uint uStack_80;
  uint uStack_7c;
  uint uStack_78;
  uint uStack_74;
  uint uStack_6c;
  uint uStack_68;
  undefined4 uStack_64;
  undefined4 uStack_60;
  uint uStack_5c;
  uint uStack_58;
  uint uStack_54;
  uint uStack_50;
  uint uStack_4c;
  uint uStack_34;
  uint uStack_30;
  undefined4 auStack_2c [2];
  
  if (param_3 != 0) {
    sscanf(param_2,&UNK_804eea88,auStack_2c);
    switch(auStack_2c[0]) {
    case 0:
      sscanf(param_2,&UNK_8052c59c,&uStack_b8);
      if ((uStack_b8 & 3) == 0) {
        if (uStack_b8 < 0x801) {
          uVar4 = *(undefined4 *)(uStack_b8 + 0xf6800000);
          puVar3 = &UNK_8052c614;
        }
        else {
          puVar3 = &UNK_8052c5e0;
          uVar4 = 0x800;
        }
        printk(puVar3,uStack_b8,uVar4);
      }
      else {
        printk(&UNK_8052c5a4);
      }
      break;
    case 1:
      sscanf(param_2,&UNK_8052c644,&uStack_bc,&uStack_b8);
      if ((uStack_bc & 3) == 0) {
        if (uStack_bc < 0x801) {
          *(uint *)(uStack_bc + 0xf6800000) = uStack_b8;
          puVar3 = &UNK_8052d940;
        }
        else {
          puVar3 = &UNK_8052c5e0;
          uStack_b8 = 0x800;
        }
        printk(puVar3,uStack_bc,uStack_b8);
      }
      else {
        printk(&UNK_8052c5a4);
      }
      break;
    case 2:
      sscanf(param_2,&UNK_8052c59c,&uStack_b8);
      if (uStack_b8 < 5) {
        param_4 = uStack_b8 * 0x51c + param_4;
        printk(&UNK_8052d9a4,uStack_b8,*(undefined1 *)(param_4 + 0x156),uStack_b8,
               *(undefined1 *)(param_4 + 0x157),uStack_b8,*(undefined1 *)(param_4 + 0x158),uStack_b8
               ,*(undefined1 *)(param_4 + 0x159));
      }
      else {
        printk(&UNK_8052d970,uStack_b8,5);
      }
      break;
    case 3:
      sscanf(param_2,&UNK_8052da10,&uStack_cc,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc);
      if (uStack_cc < 5) {
        if (uStack_c8 < 0x100) {
          if (uStack_c4 < 0x100) {
            if (uStack_c0 < 0x100) {
              if (uStack_bc < 0x100) {
                uStack_b8 = uStack_cc;
                uStack_b4 = uStack_c8;
                uStack_b0 = uStack_c4;
                uStack_ac = uStack_c0;
                uStack_a8 = uStack_bc;
                iVar2 = ark_disp_set_vde_cfg(&uStack_b8);
                if (iVar2 == 0) {
                  puVar3 = &UNK_8052daf8;
                }
                else {
                  puVar3 = &UNK_8052db14;
                }
                printk(puVar3);
              }
              else {
                printk(&UNK_8052dac4,uStack_bc);
              }
            }
            else {
              printk(&UNK_8052da8c,uStack_c0);
            }
          }
          else {
            printk(&UNK_8052da54,uStack_c4);
          }
        }
        else {
          printk(&UNK_8052da24);
        }
      }
      else {
        printk(&UNK_8052d970,uStack_cc,5);
      }
      break;
    case 4:
      sscanf(param_2,&UNK_8052c59c,&uStack_b8);
      if ((uStack_b8 & 3) == 0) {
        if (uStack_b8 < 0x201) {
          uVar4 = *(undefined4 *)(uStack_b8 + 0xf6300000);
          puVar3 = &UNK_8052db34;
        }
        else {
          puVar3 = &UNK_8052c5e0;
          uVar4 = 0x200;
        }
        printk(puVar3,uStack_b8,uVar4);
      }
      else {
        printk(&UNK_8052c5a4);
      }
      break;
    case 5:
      sscanf(param_2,&UNK_8052c644,&uStack_bc,&uStack_b8);
      if ((uStack_bc & 3) == 0) {
        if (uStack_bc < 0x201) {
          *(uint *)(uStack_bc + 0xf6300000) = uStack_b8;
          puVar3 = &UNK_8052db64;
        }
        else {
          puVar3 = &UNK_8052c5e0;
          uStack_b8 = 0x200;
        }
        printk(puVar3,uStack_bc,uStack_b8);
      }
      else {
        printk(&UNK_8052c5a4);
      }
      break;
    case 6:
      sscanf(param_2,&UNK_8052c59c,&uStack_b8);
      if (uStack_b8 < 5) {
        iVar2 = uStack_b8 * 0x51c + param_4;
        printk(&UNK_8052db94,uStack_b8,*(undefined4 *)(iVar2 + 100),*(undefined4 *)(iVar2 + 0x68),
               *(undefined4 *)(iVar2 + 0x6c),*(undefined4 *)(iVar2 + 0x6c),
               *(undefined4 *)(iVar2 + 0x70),*(undefined4 *)(iVar2 + 0x70),
               *(undefined4 *)(iVar2 + 0x74),*(undefined4 *)(iVar2 + 0x74),
               *(undefined4 *)(iVar2 + 0x78),*(undefined4 *)(iVar2 + 0x7c),
               *(undefined4 *)(iVar2 + 0xd0),*(undefined4 *)(iVar2 + 0xdc),
               *(undefined4 *)(iVar2 + 0xe8),*(undefined4 *)(iVar2 + 0x110),
               *(undefined4 *)(iVar2 + 0x114),*(undefined4 *)(iVar2 + 0x114));
        iVar2 = uStack_b8 * 0x51c + param_4;
        printk(&UNK_8052dce0,0,*(undefined4 *)(iVar2 + 0xf8),0,*(undefined4 *)(iVar2 + 0x100));
        iVar2 = param_4 + (uStack_b8 * 0x147 + 1) * 4;
        printk(&UNK_8052dce0,1,*(undefined4 *)(iVar2 + 0xf8),1,*(undefined4 *)(iVar2 + 0x100));
        printk(&UNK_8052dd30,*(undefined4 *)(uStack_b8 * 0x51c + param_4 + 0x108));
      }
      else {
        printk(&UNK_8052d970,uStack_b8,5);
      }
      break;
    case 7:
      sscanf(param_2,&UNK_8052c59c,&uStack_b8);
      if (uStack_b8 < 5) {
        iVar2 = uStack_b8 * 0x51c + param_4;
        puVar3 = &UNK_8052cee8;
        if (*(int *)(iVar2 + 0x11c) != 0) {
          puVar3 = &UNK_8051b7b8;
        }
        puVar1 = &UNK_8052ceec;
        if (*(int *)(uStack_b8 * 0x51c + param_4 + 0x120) != 0) {
          puVar1 = &UNK_8052cef0;
        }
        iVar6 = uStack_b8 * 0x51c + param_4;
        iVar8 = *(int *)(iVar6 + 0x174);
        if (iVar8 == 0) {
          puVar7 = &UNK_8052cf00;
        }
        else if (iVar8 == 1) {
          puVar7 = &UNK_8052cefc;
        }
        else if (iVar8 == 2) {
          puVar7 = &UNK_8052cf04;
        }
        else if (iVar8 == 3) {
          puVar7 = &UNK_8052cf08;
        }
        else {
          puVar7 = &UNK_8052cf0c;
          if (iVar8 == 4) {
            puVar7 = &UNK_8052cf10;
          }
        }
        iVar8 = *(int *)(uStack_b8 * 0x51c + param_4 + 0x178);
        if (iVar8 == 0) {
          puVar5 = &UNK_8052cf1c;
        }
        else if (iVar8 == 1) {
          puVar5 = &UNK_8052cf14;
        }
        else {
          puVar5 = &UNK_8052cf2c;
          if (iVar8 != 2) {
            puVar5 = &UNK_8052cf24;
          }
        }
        param_4 = uStack_b8 * 0x51c + param_4;
        printk(&UNK_8052dd50,uStack_b8,*(undefined1 *)(iVar2 + 0x118),*(undefined1 *)(iVar2 + 0x119)
               ,*(undefined1 *)(iVar2 + 0x11a),*(undefined1 *)(iVar2 + 0x11b),puVar3,puVar1,
               *(undefined4 *)(&UNK_805e6098 + *(int *)(iVar6 + 0x124) * 4),
               *(undefined4 *)(iVar6 + 0x128),*(undefined4 *)(iVar6 + 300),
               *(undefined4 *)(iVar6 + 0x130),*(undefined4 *)(iVar6 + 0x134),
               *(undefined4 *)(iVar6 + 0x138),*(undefined4 *)(iVar6 + 0x13c),
               *(undefined4 *)(iVar6 + 0x140),*(undefined4 *)(iVar6 + 0x144),
               *(undefined4 *)(iVar6 + 0x148),*(undefined4 *)(iVar6 + 0x14c),
               *(undefined4 *)(iVar6 + 0x150),
               *(undefined4 *)(&UNK_805e60dc + (uint)*(byte *)(iVar6 + 0x154) * 4),
               *(undefined1 *)(iVar6 + 0x155),*(undefined1 *)(iVar6 + 0x15a),
               *(undefined1 *)(iVar6 + 0x15b),*(undefined1 *)(iVar6 + 0x15c),
               *(undefined1 *)(iVar6 + 0x15d),*(undefined1 *)(iVar6 + 0x15e),
               *(undefined1 *)(iVar6 + 0x15f),*(undefined1 *)(iVar6 + 0x160),
               *(undefined1 *)(iVar6 + 0x161),*(undefined4 *)(iVar6 + 0x164),
               *(undefined4 *)(iVar6 + 0x168),*(undefined4 *)(iVar6 + 0x16c),
               *(undefined4 *)(iVar6 + 0x170),puVar7,puVar5,*(undefined4 *)(param_4 + 0x180),
               *(undefined4 *)(param_4 + 0x55c));
      }
      else {
        printk(&UNK_8052d970,uStack_b8,5);
      }
      break;
    case 8:
      sscanf(param_2,&UNK_8052dff4,&uStack_e8,&uStack_cc,&uStack_e4,&uStack_e0,&uStack_dc,&uStack_d8
             ,&uStack_d4,&uStack_d0,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc);
      if (uStack_e8 < 5) {
        ark_disp_copy_layer_info_to_cfg_arg(uStack_e8,&uStack_b8);
        uStack_b4 = uStack_cc;
        uStack_98 = uStack_e4;
        uStack_94 = uStack_e0;
        uStack_90 = uStack_dc;
        uStack_8c = uStack_d8;
        uStack_88 = uStack_d4;
        uStack_84 = uStack_d0;
        uStack_80 = uStack_c8;
        uStack_7c = uStack_c4;
        uStack_78 = uStack_c0;
        uStack_74 = uStack_bc;
        printk(&UNK_8052e020);
        printk(&UNK_8052e030,uStack_e4,uStack_e0,uStack_dc,uStack_d8,uStack_d4,uStack_d0);
        printk(&UNK_8052e06c,uStack_c8,uStack_c4,uStack_c0,uStack_bc);
        iVar2 = ark_disp_try_layer_cfg(&uStack_b8);
        if (iVar2 == 0) {
          printk(&UNK_8052e0c0);
          iVar2 = ark_disp_set_layer_cfg(&uStack_b8);
          if (iVar2 == 0) {
            puVar3 = &UNK_8052e0dc;
          }
          else {
            puVar3 = &UNK_8052e104;
          }
          printk(puVar3);
        }
        else {
          printk(&UNK_8052e0a4);
        }
      }
      else {
        printk(&UNK_8052d970,uStack_e8,5);
      }
      break;
    case 9:
      sscanf(param_2,&UNK_8052e130,&uStack_d8,&uStack_d4,&uStack_d0,&uStack_cc,&uStack_c8,&uStack_c4
             ,&uStack_c0,&uStack_bc);
      if (uStack_d8 < 5) {
        ark_disp_copy_layer_info_to_cfg_arg(uStack_d8,&uStack_b8);
        uStack_64 = uStack_d4;
        uStack_60 = uStack_d0;
        uStack_5c = uStack_cc;
        uStack_58 = uStack_c8;
        uStack_54 = uStack_c4;
        uStack_50 = uStack_c0;
        uStack_4c = uStack_bc;
        printk(&UNK_8052e150);
        iVar2 = ark_disp_try_layer_cfg(&uStack_b8);
        if (iVar2 == 0) {
          printk(&UNK_8052e0c0);
          iVar2 = ark_disp_set_layer_cfg(&uStack_b8);
          if (iVar2 == 0) {
            puVar3 = &UNK_8052e1dc;
          }
          else {
            puVar3 = &UNK_8052e200;
          }
          printk(puVar3);
        }
        else {
          printk(&UNK_8052e0a4);
        }
      }
      else {
        printk(&UNK_8052d970,uStack_d8,5);
      }
      break;
    case 10:
      sscanf(param_2,&UNK_8052e224,&uStack_cc,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc);
      if (uStack_cc < 5) {
        ark_disp_copy_layer_info_to_cfg_arg(uStack_cc,&uStack_b8);
        uStack_ac = uStack_c8;
        uStack_a8 = uStack_c4;
        uStack_6c = uStack_c0;
        uStack_68 = uStack_bc;
        printk(&UNK_8052e238);
        iVar2 = ark_disp_try_layer_cfg(&uStack_b8);
        if (iVar2 == 0) {
          printk(&UNK_8052e0c0);
          iVar2 = ark_disp_set_layer_cfg(&uStack_b8);
          if (iVar2 == 0) {
            puVar3 = &UNK_8052e284;
          }
          else {
            puVar3 = &UNK_8052e2ac;
          }
          printk(puVar3);
        }
        else {
          printk(&UNK_8052e0a4);
        }
      }
      else {
        printk(&UNK_8052d970,uStack_cc,5);
      }
      break;
    case 0xb:
      sscanf(param_2,&UNK_8052e2d8,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc,&uStack_b8);
      printk(&UNK_8052e2ec,uStack_c8,uStack_c4,uStack_c0,uStack_bc,uStack_b8);
      iVar2 = ark_disp_set_layer_priority_lcd(uStack_c8,uStack_c4,uStack_c0,uStack_bc,uStack_b8);
      if (iVar2 == 0) {
        puVar3 = &UNK_8052e364;
      }
      else {
        puVar3 = &UNK_8052e384;
      }
      printk(puVar3);
      break;
    case 0xc:
      sscanf(param_2,&UNK_8052e2d8,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc,&uStack_b8);
      printk(&UNK_8052e3a8,uStack_c8,uStack_c4,uStack_c0,uStack_bc,uStack_b8);
      iVar2 = ark_disp_set_layer_priority_tvenc(uStack_c8,uStack_c4,uStack_c0,uStack_bc,uStack_b8);
      if (iVar2 == 0) {
        puVar3 = &UNK_8052e424;
      }
      else {
        puVar3 = &UNK_8052e448;
      }
      printk(puVar3);
      break;
    case 0xd:
      sscanf(param_2,&UNK_8052e470,&uStack_cc,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc);
      if (uStack_cc < 5) {
        ark_disp_copy_layer_info_to_cfg_arg(uStack_cc,&uStack_b8);
        uStack_b0 = uStack_c8;
        uStack_9c = uStack_c4;
        uStack_34 = uStack_c0;
        uStack_30 = uStack_bc;
        printk(&UNK_8052e484,uStack_cc,uStack_c8,uStack_c4,uStack_c0,uStack_bc);
        iVar2 = ark_disp_try_layer_cfg(&uStack_b8);
        if (iVar2 == 0) {
          printk(&UNK_8052e0c0);
          iVar2 = ark_disp_set_layer_cfg(&uStack_b8);
          if (iVar2 == 0) {
            puVar3 = &UNK_8052e4c8;
          }
          else {
            puVar3 = &UNK_8052e4e4;
          }
          printk(puVar3);
        }
        else {
          printk(&UNK_8052e0a4);
        }
      }
      else {
        printk(&UNK_8052d970,uStack_cc,5);
      }
      break;
    case 0xe:
      sscanf(param_2,&UNK_8052c59c,&uStack_b8);
      if (uStack_b8 < 5) {
        iVar2 = *(int *)(uStack_b8 * 0x51c + param_4 + 0x4f8);
        if (iVar2 == 1) {
          puVar3 = &UNK_8052cf34;
        }
        else {
          puVar3 = &UNK_8052cf48;
          if (iVar2 != 2) {
            puVar3 = &UNK_804defdc;
          }
        }
        iVar2 = uStack_b8 * 0x51c + param_4;
        iVar6 = *(int *)(iVar2 + 0x514);
        if (iVar6 == 0x31424752) {
          puVar1 = &UNK_8052cf70;
        }
        else if (iVar6 == 0x34343452) {
          puVar1 = &UNK_8052cf5c;
        }
        else if (iVar6 == 0x4f424752) {
          puVar1 = &UNK_8052cf84;
        }
        else if (iVar6 == 0x50424752) {
          puVar1 = &UNK_8052cf98;
        }
        else if (iVar6 == 0x51424752) {
          puVar1 = &UNK_8052cfac;
        }
        else if (iVar6 == 0x52424752) {
          puVar1 = &UNK_8052cfc4;
        }
        else if (iVar6 == 0x33524742) {
          puVar1 = &UNK_8052cfdc;
        }
        else if (iVar6 == 0x33424752) {
          puVar1 = &UNK_8052cff0;
        }
        else if (iVar6 == 0x34524742) {
          puVar1 = &UNK_8052d004;
        }
        else if (iVar6 == 0x34424752) {
          puVar1 = &UNK_8052d018;
        }
        else if (iVar6 == 0x59455247) {
          puVar1 = &UNK_8052d02c;
        }
        else if (iVar6 == 0x20363159) {
          puVar1 = &UNK_8052d040;
        }
        else if (iVar6 == 0x384c4150) {
          puVar1 = &UNK_8052d054;
        }
        else if (iVar6 == 0x39555659) {
          puVar1 = &UNK_8052d068;
        }
        else if (iVar6 == 0x32315659) {
          puVar1 = &UNK_8052d07c;
        }
        else if (iVar6 == 0x56595559) {
          puVar1 = &UNK_8052d090;
        }
        else if (iVar6 == 0x59565955) {
          puVar1 = &UNK_8052d0a4;
        }
        else if (iVar6 == 0x59555956) {
          puVar1 = &UNK_8052d0b8;
        }
        else if (iVar6 == 0x50323234) {
          puVar1 = &UNK_8052d0cc;
        }
        else if (iVar6 == 0x50313134) {
          puVar1 = &UNK_8052d0e4;
        }
        else if (iVar6 == 0x50313459) {
          puVar1 = &UNK_8052d0fc;
        }
        else if (iVar6 == 0x34343459) {
          puVar1 = &UNK_8052d110;
        }
        else if (iVar6 == 0x4f565559) {
          puVar1 = &UNK_8052d124;
        }
        else if (iVar6 == 0x50565559) {
          puVar1 = &UNK_8052d138;
        }
        else if (iVar6 == 0x34565559) {
          puVar1 = &UNK_8052d14c;
        }
        else if (iVar6 == 0x3231564e) {
          puVar1 = &UNK_8052d160;
        }
        else if (iVar6 == 0x3132564e) {
          puVar1 = &UNK_8052d174;
        }
        else if (iVar6 == 0x3631564e) {
          puVar1 = &UNK_8052d188;
        }
        else if (iVar6 == 0x39565559) {
          puVar1 = &UNK_8052d19c;
        }
        else if (iVar6 == 0x32315559) {
          puVar1 = &UNK_8052d1b0;
        }
        else if (iVar6 == 0x56555959) {
          puVar1 = &UNK_8052d1c4;
        }
        else if (iVar6 == 0x34324948) {
          puVar1 = &UNK_8052d1d8;
        }
        else if (iVar6 == 0x32314d48) {
          puVar1 = &UNK_8052d1ec;
        }
        else if (iVar6 == 0x31384142) {
          puVar1 = &UNK_8052d200;
        }
        else if (iVar6 == 0x47524247) {
          puVar1 = &UNK_8052d214;
        }
        else if (iVar6 == 0x30314142) {
          puVar1 = &UNK_8052d228;
        }
        else if (iVar6 == 0x30314442) {
          puVar1 = &UNK_8052d240;
        }
        else if (iVar6 == 0x32525942) {
          puVar1 = &UNK_8052d25c;
        }
        else if (iVar6 == 0x47504a4d) {
          puVar1 = &UNK_8052d274;
        }
        else if (iVar6 == 0x4745504a) {
          puVar1 = &UNK_8052d288;
        }
        else if (iVar6 == 0x64737664) {
          puVar1 = &UNK_8052d29c;
        }
        else if (iVar6 == 0x4745504d) {
          puVar1 = &UNK_8052d2ac;
        }
        else if (iVar6 == 0x41564e57) {
          puVar1 = &UNK_8052d2c0;
        }
        else if (iVar6 == 0x30313953) {
          puVar1 = &UNK_8052d2d4;
        }
        else if (iVar6 == 0x31435750) {
          puVar1 = &UNK_8052d2ec;
        }
        else if (iVar6 == 0x32435750) {
          puVar1 = &UNK_8052d300;
        }
        else if (iVar6 == 0x35323645) {
          puVar1 = &UNK_8052d314;
        }
        else if (iVar6 == 0x31303553) {
          puVar1 = &UNK_8052d32c;
        }
        else if (iVar6 == 0x35303553) {
          puVar1 = &UNK_8052d344;
        }
        else if (iVar6 == 0x38303553) {
          puVar1 = &UNK_8052d35c;
        }
        else if (iVar6 == 0x31363553) {
          puVar1 = &UNK_8052d374;
        }
        else if (iVar6 == 0x37303250) {
          puVar1 = &UNK_8052d38c;
        }
        else if (iVar6 == 0x47504a50) {
          puVar1 = &UNK_8052d3a0;
        }
        else {
          puVar1 = &UNK_8052d3b4;
          if (iVar6 != 0x55595659) {
            puVar1 = &UNK_804defdc;
          }
        }
        iVar6 = *(int *)(uStack_b8 * 0x51c + param_4 + 0x518);
        if (iVar6 == 0) {
          puVar7 = &UNK_8052d3d8;
        }
        else if (iVar6 == 1) {
          puVar7 = &UNK_8052d3c8;
        }
        else if (iVar6 == 2) {
          puVar7 = &UNK_8052d3e8;
        }
        else if (iVar6 == 3) {
          puVar7 = &UNK_8052d3f8;
        }
        else if (iVar6 == 4) {
          puVar7 = &UNK_8052d40c;
        }
        else if (iVar6 == 5) {
          puVar7 = &UNK_8052d424;
        }
        else if (iVar6 == 6) {
          puVar7 = &UNK_8052d438;
        }
        else if (iVar6 == 7) {
          puVar7 = &UNK_8052d44c;
        }
        else if (iVar6 == 8) {
          puVar7 = &UNK_8052d464;
        }
        else {
          puVar7 = &UNK_804defdc;
          if (iVar6 == 9) {
            puVar7 = &UNK_8052d480;
          }
        }
        iVar6 = uStack_b8 * 0x51c + param_4;
        iVar8 = *(int *)(iVar6 + 0x524);
        if (iVar8 == 1) {
          puVar5 = &UNK_8052d4b8;
        }
        else if (iVar8 == 2) {
          puVar5 = &UNK_8052d49c;
        }
        else if (iVar8 == 3) {
          puVar5 = &UNK_8052d4d4;
        }
        else if (iVar8 == 4) {
          puVar5 = &UNK_8052d4ec;
        }
        else if (iVar8 == 5) {
          puVar5 = &UNK_8052d504;
        }
        else if (iVar8 == 6) {
          puVar5 = &UNK_8052d524;
        }
        else if (iVar8 == 7) {
          puVar5 = &UNK_8052d544;
        }
        else {
          puVar5 = &UNK_8052d55c;
          if (iVar8 != 8) {
            puVar5 = &UNK_804defdc;
          }
        }
        param_4 = uStack_b8 * 0x51c + param_4;
        printk(&UNK_8052e504,uStack_b8,puVar3,*(undefined4 *)(iVar2 + 0x50c),
               *(undefined4 *)(iVar2 + 0x510),puVar1,puVar7,*(undefined4 *)(iVar6 + 0x51c),
               *(undefined4 *)(iVar6 + 0x520),puVar5,*(undefined4 *)(param_4 + 0x530),
               *(undefined4 *)(param_4 + 0x534),*(undefined1 *)(param_4 + 0x538),
               *(undefined4 *)(param_4 + 0x4ec),*(undefined4 *)(param_4 + 0x550),
               *(undefined4 *)(param_4 + 0x554),*(undefined4 *)(param_4 + 0x558));
      }
      else {
        printk(&UNK_8052d970,uStack_b8,5);
      }
      break;
    case 0xf:
      iVar2 = ark_disp_get_tvenc_cfg(&uStack_b8);
      if (iVar2 == 0) {
        if (uStack_b4 == 0) {
          puVar3 = &UNK_8052d598;
        }
        else if (uStack_b4 == 1) {
          puVar3 = &UNK_8052d574;
        }
        else if (uStack_b4 == 2) {
          puVar3 = &UNK_8052d5bc;
        }
        else if (uStack_b4 == 3) {
          puVar3 = &UNK_8052d5e0;
        }
        else if (uStack_b4 == 4) {
          puVar3 = &UNK_8052d604;
        }
        else if (uStack_b4 == 5) {
          puVar3 = &UNK_8052d628;
        }
        else if (uStack_b4 == 6) {
          puVar3 = &UNK_8052d64c;
        }
        else if (uStack_b4 == 7) {
          puVar3 = &UNK_8052d670;
        }
        else if (uStack_b4 == 8) {
          puVar3 = &UNK_8052d694;
        }
        else if (uStack_b4 == 9) {
          puVar3 = &UNK_8052d6bc;
        }
        else if (uStack_b4 == 10) {
          puVar3 = &UNK_8052d6e0;
        }
        else if (uStack_b4 == 0xb) {
          puVar3 = &UNK_8052d704;
        }
        else if (uStack_b4 == 0xc) {
          puVar3 = &UNK_8052d720;
        }
        else if (uStack_b4 == 0xd) {
          puVar3 = &UNK_8052d73c;
        }
        else if (uStack_b4 == 0xe) {
          puVar3 = &UNK_8052d75c;
        }
        else if (uStack_b4 == 0xf) {
          puVar3 = &UNK_8052d77c;
        }
        else if (uStack_b4 == 0x10) {
          puVar3 = &UNK_8052d7a0;
        }
        else if (uStack_b4 == 0x11) {
          puVar3 = &UNK_8052d7c4;
        }
        else if (uStack_b4 == 0x12) {
          puVar3 = &UNK_8052d7e8;
        }
        else if (uStack_b4 == 0x13) {
          puVar3 = &UNK_8052d80c;
        }
        else if (uStack_b4 == 0x14) {
          puVar3 = &UNK_8052d830;
        }
        else if (uStack_b4 == 0x15) {
          puVar3 = &UNK_8052d854;
        }
        else {
          puVar3 = &UNK_8052d878;
          if (uStack_b4 != 0x16) {
            puVar3 = &UNK_804defdc;
          }
        }
        printk(&UNK_8052e690,uStack_b8,puVar3,uStack_b0,uStack_ac,uStack_a8);
      }
      else {
        printk(&UNK_8052e674,_UNK_802d9f0c,0x46d);
      }
      break;
    case 0x10:
      sscanf(param_2,&UNK_8052e73c,&uStack_cc,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc);
      uStack_b8 = uStack_cc;
      uStack_b4 = uStack_c8;
      uStack_b0 = uStack_c4;
      uStack_ac = uStack_c0;
      uStack_a8 = uStack_bc;
      iVar2 = ark_disp_set_tvenc_cfg(&uStack_b8);
      if (iVar2 == 0) {
        puVar3 = &UNK_8052e750;
      }
      else {
        puVar3 = &UNK_8052e770;
      }
      printk(puVar3);
      break;
    case 0x11:
      iVar2 = ark_disp_get_lcd_cfg(&uStack_b8);
      if (iVar2 == 0) {
        if (uStack_b4 == 0) {
          puVar3 = &UNK_8052d8c0;
        }
        else if (uStack_b4 == 1) {
          puVar3 = &UNK_8052d89c;
        }
        else if (uStack_b4 == 2) {
          puVar3 = &UNK_8052d8e4;
        }
        else if (uStack_b4 == 3) {
          puVar3 = &UNK_8052d908;
        }
        else {
          puVar3 = &UNK_8052d920;
          if (uStack_b4 != 6) {
            puVar3 = &UNK_804defdc;
          }
        }
        printk(&UNK_8052e794,uStack_b8,puVar3,uStack_b0,uStack_ac,uStack_a8);
      }
      else {
        printk(&UNK_8052e674,_UNK_802d9f0c,0x4b5);
      }
      break;
    case 0x12:
      sscanf(param_2,&UNK_8052e73c,&uStack_cc,&uStack_c8,&uStack_c4,&uStack_c0,&uStack_bc);
      uStack_b8 = uStack_cc;
      uStack_b4 = uStack_c8;
      uStack_b0 = uStack_c4;
      uStack_ac = uStack_c0;
      uStack_a8 = uStack_bc;
      iVar2 = ark_disp_set_lcd_cfg(&uStack_b8);
      if (iVar2 == 0) {
        puVar3 = &UNK_8052e838;
      }
      else {
        puVar3 = &UNK_8052e854;
      }
      printk(puVar3);
      break;
    default:
      printk(&UNK_8052c650);
      break;
    case 0x15:
      sscanf(param_2,&UNK_8052e874,&uStack_b8);
      printk(&UNK_8052e87c,uStack_b8);
      iVar2 = ark_disp_set_itu656in_en(uStack_b8);
      if (iVar2 == 0) {
        puVar3 = &UNK_8052e8c4;
      }
      else {
        puVar3 = &UNK_8052e8a4;
      }
      printk(puVar3,*(undefined1 *)(param_4 + 0x1a92));
      break;
    case 0x16:
      break;
    case 0x17:
      if (*(int *)(param_4 + 0x120) == 1) {
        ark_disp_set_osd_en_tvenc(1,0);
      }
      else {
        ark_disp_set_osd_en_lcd(1,0);
      }
      if (uRam805eeed4 == 3) {
        ark_disp_set_osd_video_en(param_4 + 0x14b8,0);
      }
      uRam805fd088 = 1;
      break;
    case 0x18:
      sscanf(param_2,&UNK_8052e874,&uStack_b8);
      if (uRam805eeed4 < 2) {
        param_4 = param_4 + 0x48;
      }
      else {
        param_4 = param_4 + 0xf9c;
      }
      ark_disp_set_osd_video_en(param_4,uStack_b8);
      break;
    case 0x19:
      sscanf(param_2,&UNK_8052e874,&uStack_b8);
      ark_disp_set_tvenc_en(0,uStack_b8);
    }
    return param_3;
  }
  return 0;
}


```

## Function: `ark_disp_read_proc` (@ 802d9f10)

```c

int ark_disp_read_proc(int param_1)

{
  int iVar1;
  int iVar2;
  int in_stack_00000004;
  
  iVar1 = sprintf(param_1,&UNK_8052e8e8,0,1,2,3,6);
  iVar2 = sprintf(param_1 + iVar1,&UNK_8052fbe8,*(undefined1 *)(in_stack_00000004 + 0x1a90),
                  *(undefined1 *)(in_stack_00000004 + 0x1a91),
                  *(undefined1 *)(in_stack_00000004 + 0x1a92),
                  *(undefined4 *)(in_stack_00000004 + 0x1a94),
                  *(undefined4 *)(in_stack_00000004 + 0x1aa0),
                  *(undefined4 *)(in_stack_00000004 + 0x1bac),
                  *(undefined4 *)(in_stack_00000004 + 0x1c40));
  return iVar1 + iVar2;
}


```

## Function: `ark_display_fasync` (@ 802d9fa0)

```c

void ark_display_fasync(void)

{
  fasync_helper();
  return;
}


```

## Function: `ark_disp_release` (@ 802d9fb4)

```c

undefined4 ark_disp_release(undefined4 param_1,int param_2,undefined4 param_3,undefined4 param_4)

{
  if ((*(uint *)(param_2 + 0x18) & 0x2000) != 0) {
    ark_display_fasync(0xffffffff,param_2,0,*(uint *)(param_2 + 0x18),param_4);
  }
  return 0;
}


```

## Function: `ark_disp_ioctl` (@ 802d9fd8)

```c

undefined4 ark_disp_ioctl(int param_1,uint param_2,uint param_3)

{
  int iVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  int iVar5;
  undefined1 auStack_a0 [4];
  uint uStack_9c;
  uint uStack_98;
  uint uStack_94;
  uint uStack_90;
  uint uStack_8c;
  uint uStack_88;
  uint uStack_84;
  uint uStack_7c;
  uint uStack_78;
  uint uStack_74;
  uint uStack_70;
  
  iVar5 = *(int *)(param_1 + 0x68);
  if (param_2 == 0x4004a00f) {
    *(undefined1 *)(iVar5 + 0x1ac9) = 1;
    return 0;
  }
  if (param_2 < 0x4004a010) {
    if (param_2 == 0x4004a004) {
      if (param_3 == 0) {
        return 0xffffffea;
      }
      uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
      uVar2 = param_3 + 0x8c;
      uVar3 = uVar2;
      if (param_3 < 0xffffff74) {
        uVar3 = uVar2 - (uVar4 + 1);
      }
      if (param_3 < 0xffffff74 && uVar2 <= uVar4) {
        uVar4 = 0;
      }
      if (uVar4 != 0) {
        __memzero(&uStack_9c,0x8c,uVar3);
        return 0xfffffff2;
      }
      iVar5 = __copy_from_user(&uStack_9c,param_3,0x8c);
      if (iVar5 != 0) {
        return 0xfffffff2;
      }
      if (4 < uStack_9c) {
        return 0xffffffea;
      }
      if (1 < uStack_98) {
        return 0xffffffea;
      }
      if (1 < uStack_94) {
        return 0xffffffea;
      }
      if (1 < uStack_90) {
        return 0xffffffea;
      }
      if (uStack_88 < 2) {
        if (1 < uStack_84) {
          return 0xffffffea;
        }
        if (0x780 < uStack_7c) {
          return 0xffffffea;
        }
        if (0x438 < uStack_78) {
          return 0xffffffea;
        }
        if (uStack_74 < 0x781) {
          if (0x438 < uStack_70) {
            return 0xffffffea;
          }
          iVar5 = ark_disp_try_layer_cfg(&uStack_9c);
          if (iVar5 == 0) {
            iVar5 = ark_disp_set_layer_cfg(&uStack_9c);
            if (iVar5 == 0) {
              return 0;
            }
            return 0xfffffff2;
          }
          return 0xfffffff2;
        }
        return 0xffffffea;
      }
      return 0xffffffea;
    }
    if (param_2 < 0x4004a005) {
      if (param_2 == 0x4004a000) {
        return 0;
      }
      if (param_2 == 0x4004a002) {
        if (param_3 == 0) {
          return 0xffffffea;
        }
        uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        uVar2 = param_3 + 0x14;
        uVar3 = uVar2;
        if (param_3 < 0xffffffec) {
          uVar3 = uVar2 - (uVar4 + 1);
        }
        if (param_3 < 0xffffffec && uVar2 <= uVar4) {
          uVar4 = 0;
        }
        if (uVar4 != 0) {
          __memzero(&uStack_9c,0x14,uVar3);
          return 0xfffffff2;
        }
        iVar5 = __copy_from_user(&uStack_9c,param_3,0x14);
        if (iVar5 != 0) {
          return 0xfffffff2;
        }
        if (4 < uStack_9c) {
          return 0xffffffea;
        }
        if (0xff < uStack_98) {
          return 0xffffffea;
        }
        if (0xff < uStack_94) {
          return 0xffffffea;
        }
        if (0xff < uStack_90) {
          return 0xffffffea;
        }
        if (uStack_8c < 0x100) {
          iVar5 = ark_disp_set_vde_cfg(&uStack_9c);
          if (iVar5 == 0) {
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xffffffea;
      }
      if (param_2 == 0xa01b) {
        *(undefined4 *)(iVar5 + 0x1c88) = 1;
        return 0;
      }
    }
    else {
      if (param_2 == 0x4004a00d) {
        iVar5 = ark_disp_set_itu656in_en(1);
        if (iVar5 == 0) {
          return 0;
        }
        return 0xfffffff2;
      }
      if (0x4004a00d < param_2) {
        iVar5 = ark_disp_set_itu656in_en(0);
        if (iVar5 == 0) {
          return 0;
        }
        return 0xfffffff2;
      }
      if (param_2 == 0x4004a00a) {
        if (param_3 == 0) {
          return 0xffffffea;
        }
        uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        uVar2 = param_3 + 0x14;
        uVar3 = uVar2;
        if (param_3 < 0xffffffec) {
          uVar3 = uVar2 - (uVar4 + 1);
        }
        if (param_3 < 0xffffffec && uVar2 <= uVar4) {
          uVar4 = 0;
        }
        if (uVar4 != 0) {
          __memzero(&uStack_9c,0x14,uVar3);
          return 0xfffffff2;
        }
        iVar1 = __copy_from_user(&uStack_9c,param_3,0x14);
        if (iVar1 != 0) {
          return 0xfffffff2;
        }
        if (uStack_9c < 2) {
          if (uStack_9c == 0) {
            *(undefined4 *)(iVar5 + 0x14ec) = 0;
          }
          iVar5 = ark_disp_set_tvenc_cfg(&uStack_9c);
          if (iVar5 == 0) {
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xffffffea;
      }
    }
  }
  else {
    if (param_2 == 0xc004a003) {
      if (param_3 == 0) {
        return 0xffffffea;
      }
      uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
      uVar2 = param_3 + 0x8c;
      uVar3 = uVar2;
      if (param_3 < 0xffffff74) {
        uVar3 = uVar2 - (uVar4 + 1);
      }
      if (param_3 < 0xffffff74 && uVar2 <= uVar4) {
        uVar4 = 0;
      }
      if (uVar4 != 0) {
        __memzero(&uStack_9c,0x8c,uVar3);
        return 0xfffffff2;
      }
      iVar5 = __copy_from_user(&uStack_9c,param_3,0x8c);
      if (iVar5 != 0) {
        return 0xfffffff2;
      }
      if (uStack_9c < 5) {
        iVar5 = ark_disp_get_layer_cfg(&uStack_9c);
        if (iVar5 != 0) {
          return 0xfffffff2;
        }
        uVar3 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        if (param_3 < 0xffffff74 && param_3 + 0x8c <= uVar3) {
          uVar3 = 0;
        }
        if (uVar3 == 0) {
          iVar5 = __copy_to_user(param_3,&uStack_9c,0x8c);
          if (iVar5 == 0) {
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xfffffff2;
      }
      return 0xffffffea;
    }
    if (param_2 < 0xc004a004) {
      if (param_2 == 0x4004a01a) {
        uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        uVar2 = param_3 + 4;
        uVar3 = uVar2;
        if (param_3 < 0xfffffffc) {
          uVar3 = uVar2 - (uVar4 + 1);
        }
        if (param_3 < 0xfffffffc && uVar2 <= uVar4) {
          uVar4 = 0;
        }
        if (uVar4 == 0) {
          iVar1 = __copy_from_user(&uStack_9c,param_3,4);
          if (iVar1 == 0) {
            printk(&UNK_8052fca0,*(undefined4 *)(iVar5 + 0x1c84),uStack_9c);
            ark_disp_set_gui_tvout(uStack_9c);
            return 0;
          }
        }
        else {
          __memzero(&uStack_9c,4,uVar3);
        }
        return 0xfffffff2;
      }
      if (param_2 == 0xc004a001) {
        if (param_3 == 0) {
          return 0xffffffea;
        }
        uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        uVar2 = param_3 + 0x14;
        uVar3 = uVar2;
        if (param_3 < 0xffffffec) {
          uVar3 = uVar2 - (uVar4 + 1);
        }
        if (param_3 < 0xffffffec && uVar2 <= uVar4) {
          uVar4 = 0;
        }
        if (uVar4 != 0) {
          __memzero(&uStack_9c,0x14,uVar3);
          return 0xfffffff2;
        }
        iVar5 = __copy_from_user(&uStack_9c,param_3,0x14);
        if (iVar5 != 0) {
          return 0xfffffff2;
        }
        if (uStack_9c < 5) {
          iVar5 = ark_disp_get_vde_cfg(&uStack_9c);
          if (iVar5 != 0) {
            return 0xfffffff2;
          }
          uVar3 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
          if (param_3 < 0xffffffec && param_3 + 0x14 <= uVar3) {
            uVar3 = 0;
          }
          if (uVar3 == 0) {
            iVar5 = __copy_to_user(param_3,&uStack_9c,0x14);
            if (iVar5 == 0) {
              return 0;
            }
            return 0xfffffff2;
          }
          return 0xfffffff2;
        }
        return 0xffffffea;
      }
      if (param_2 == 0x4004a010) {
        *(undefined1 *)(iVar5 + 0x1ac9) = 0;
        return 0;
      }
    }
    else {
      if (param_2 == 0xc004a01c) {
        if (param_3 == 0) {
          return 0xffffffea;
        }
        if ((iRam805eeecc == 0) || (iRam805eeed0 == 0)) {
          uStack_9c = 0;
          uStack_98 = 0;
          uStack_94 = iRam805eecdc;
          uStack_90 = iRam805eece0;
        }
        else {
          uStack_9c = uRam805eeec4;
          uStack_98 = uRam805eeec8;
          uStack_94 = iRam805eeecc;
          uStack_90 = iRam805eeed0;
        }
        uVar3 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        if (param_3 < 0xfffffff0 && param_3 + 0x10 <= uVar3) {
          uVar3 = 0;
        }
        if (uVar3 == 0) {
          iVar5 = __copy_to_user(param_3,&uStack_9c,0x10);
          if (iVar5 == 0) {
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xfffffff2;
      }
      if (param_2 == 0xc004a01d) {
        if (param_3 == 0) {
          return 0xffffffea;
        }
        uStack_9c = uRam805eecd4;
        uStack_98 = iRam805eecdc;
        uStack_94 = iRam805eece0;
        if ((iRam805eed3c == 0) || (iRam805eed40 == 0)) {
          uStack_90 = iRam805eecdc;
          uStack_8c = iRam805eece0;
        }
        else {
          uStack_90 = iRam805eed3c;
          uStack_8c = iRam805eed40;
        }
        uVar3 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        if (param_3 < 0xffffffec && param_3 + 0x14 <= uVar3) {
          uVar3 = 0;
        }
        if (uVar3 == 0) {
          iVar5 = __copy_to_user(param_3,&uStack_9c,0x14);
          if (iVar5 == 0) {
            return 0;
          }
          return 0xfffffff2;
        }
        return 0xfffffff2;
      }
      if (param_2 == 0xc004a009) {
        if (param_3 == 0) {
          return 0xffffffea;
        }
        uVar4 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
        uVar2 = param_3 + 0x14;
        uVar3 = uVar2;
        if (param_3 < 0xffffffec) {
          uVar3 = uVar2 - (uVar4 + 1);
        }
        if (param_3 < 0xffffffec && uVar2 <= uVar4) {
          uVar4 = 0;
        }
        if (uVar4 != 0) {
          __memzero(&uStack_9c,0x14,uVar3);
          return 0xfffffff2;
        }
        iVar5 = __copy_from_user(&uStack_9c,param_3,0x14);
        if (iVar5 != 0) {
          return 0xfffffff2;
        }
        iVar5 = ark_disp_get_tvenc_cfg(&uStack_9c);
        if (iVar5 == 0) {
          uVar3 = *(uint *)(((uint)auStack_a0 & 0xffffe000) + 8);
          if (param_3 < 0xffffffec && param_3 + 0x14 <= uVar3) {
            uVar3 = 0;
          }
          if (uVar3 == 0) {
            iVar5 = __copy_to_user(param_3,&uStack_9c,0x14);
            if (iVar5 == 0) {
              return 0;
            }
            return 0xfffffff2;
          }
          return 0xfffffff2;
        }
        return 0xfffffff2;
      }
    }
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_set_tvout_next_oddfield_bufaddr` (@ 802dab3c)

```c

void ark_disp_set_tvout_next_oddfield_bufaddr(undefined4 param_1)

{
  uRam805fd098 = param_1;
  return;
}


```

## Function: `ark_disp_set_tvout_next_evenfield_bufaddr` (@ 802dab4c)

```c

void ark_disp_set_tvout_next_evenfield_bufaddr(undefined4 param_1)

{
  uRam805fd09c = param_1;
  return;
}


```

## Function: `ark_disp_set_carback_track_next_bufaddr` (@ 802dab5c)

```c

void ark_disp_set_carback_track_next_bufaddr(undefined4 param_1)

{
  uRam805fd0a0 = param_1;
  return;
}


```

## Function: `ark_disp_set_animation_next_bufaddr` (@ 802dab6c)

```c

void ark_disp_set_animation_next_bufaddr(int param_1)

{
  iRam805fd0a4 = param_1;
  if (param_1 != 0) {
    do {
    } while (param_1 != 0);
    return;
  }
  return;
}


```

## Function: `ark_disp_set_carback_track_show` (@ 802dab94)

```c

void ark_disp_set_carback_track_show(void)

{
  uRam805fd0a8 = 1;
  return;
}


```

## Function: `ark_disp_set_layer_en` (@ 802daba8)

```c

undefined4 ark_disp_set_layer_en(int param_1,int param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  int iVar2;
  int iVar3;
  bool bVar4;
  
  iVar1 = iRam805fd0ac;
  if (4 < param_1 || iRam805fd0ac == 0) {
    return 0xffffffea;
  }
  bVar4 = param_2 != 0;
  *(bool *)(param_1 * 0x51c + iRam805fd0ac + 0x118) = bVar4;
  if (2 < param_1) {
    iVar3 = param_1 + -3;
    if (!bVar4) {
      iVar2 = *(int *)(param_1 * 0x51c + iVar1 + 0x120);
      if (iVar2 == 0) {
        ark_disp_set_video_en_lcd(iVar3,0);
        return 0;
      }
      ark_disp_set_video_en_tvenc(iVar3,0,iVar1,iVar2,param_4);
      return 0;
    }
    if (*(int *)(param_1 * 0x51c + iVar1 + 0x120) == 0) {
      ark_disp_set_video_clk_sel(iVar3,0);
      ark_disp_set_video_en_lcd(iVar3,1);
      return 0;
    }
    ark_disp_set_video_clk_sel(iVar3,1);
    ark_disp_set_video_en_tvenc(iVar3,1);
    return 0;
  }
  if (!bVar4) {
    if (*(int *)(param_1 * 0x51c + iVar1 + 0x120) == 0) {
      ark_disp_set_osd_en_lcd(param_1,0);
      return 0;
    }
    ark_disp_set_osd_en_tvenc(param_1,0);
    return 0;
  }
  if (*(int *)(param_1 * 0x51c + iVar1 + 0x120) == 0) {
    ark_disp_set_osd_frame_mode(param_1,0);
    ark_disp_set_osd_clk_sel(param_1,0);
    ark_disp_set_osd_en_lcd(param_1,1);
    return 0;
  }
  ark_disp_set_osd_frame_mode(param_1,*(undefined1 *)(iVar1 + 0x19eb));
  ark_disp_set_osd_clk_sel(param_1,1);
  ark_disp_set_osd_en_tvenc(param_1,1);
  return 0;
}


```

## Function: `ark_disp_set_tvenc_cfg` (@ 802dad38)

```c

undefined4
ark_disp_set_tvenc_cfg(int *param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  int iVar2;
  undefined4 uVar3;
  
  iVar1 = iRam805fd0ac;
  if (3 < *(int *)(&UNK_805e6188 + iRam805fd094 * 0x78)) {
    return 0;
  }
  if (iRam805fd0ac != 0) {
    if ((param_1[1] != *(int *)(iRam805fd0ac + 0x19e4)) &&
       (iVar2 = ark_disp_set_tvenc_out_mode(), iVar2 != 0)) {
      return 0xffffffff;
    }
    switch(param_1[1]) {
    case 2:
    case 3:
    case 4:
    case 5:
    case 9:
    case 10:
    case 0xf:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x15:
    case 0x16:
      uVar3 = 0;
      *(undefined1 *)(iVar1 + 0x19eb) = 0;
      break;
    default:
      uVar3 = 1;
      *(undefined1 *)(iVar1 + 0x19eb) = 1;
    }
    ark_disp_set_tvenc_en(param_1[1],*param_1,uVar3,iVar1 + 0x1000,param_4);
    ark_disp_set_tvenc_backcolor((char)param_1[2],(char)param_1[3],(char)param_1[4]);
    *(bool *)(iVar1 + 0x19e0) = *param_1 != 0;
    *(int *)(iVar1 + 0x19e4) = param_1[1];
    *(char *)(iVar1 + 0x19e8) = (char)param_1[2];
    *(char *)(iVar1 + 0x19e9) = (char)param_1[3];
    *(char *)(iVar1 + 0x19ea) = (char)param_1[4];
    return 0;
  }
  return 0xffffffff;
}


```

## Function: `ark_disp_set_gui_tvout_frame_addr` (@ 802db074)

```c

void ark_disp_set_gui_tvout_frame_addr(undefined4 param_1)

{
  uRam805fd0b4 = param_1;
  return;
}


```

## Function: `ark_disp_set_osd_video_en` (@ 802db084)

```c

undefined4 ark_disp_set_osd_video_en(int *param_1)

{
  int iVar1;
  
  iVar1 = *param_1;
  if (iVar1 < 3) {
    if (param_1[0x36] == 1) {
      ark_disp_set_osd_en_tvenc(iVar1);
    }
    else {
      ark_disp_set_osd_en_lcd(iVar1);
    }
  }
  else if (param_1[0x36] == 1) {
    ark_disp_set_video_en_tvenc(iVar1 + -3);
  }
  else {
    ark_disp_set_video_en_lcd(iVar1 + -3);
  }
  return 0;
}


```

## Function: `ark_disp_set_fb0_en` (@ 802db0e4)

```c

void ark_disp_set_fb0_en(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4
                        )

{
  if (1 < uRam805eeed4) {
    ark_disp_set_osd_video_en(iRam805fd0ac + 0xf9c,param_1,param_3,0x805fd094,param_4);
    return;
  }
  ark_disp_set_osd_video_en(iRam805fd0ac + 0x48,param_1,param_3,0x805fd094,param_4);
  return;
}


```

## Function: `is_two_screen_display` (@ 802db134)

```c

bool is_two_screen_display(int param_1)

{
  return *(int *)(param_1 + 0x3c) != 0x1f && *(int *)(param_1 + 0x3c) != 0;
}


```

## Function: `ark_disp_copy_layer_info_to_cfg_arg` (@ 802db1a0)

```c

undefined4 ark_disp_copy_layer_info_to_cfg_arg(int param_1,int *param_2)

{
  int iVar1;
  
  iVar1 = iRam805fd0ac;
  if (iRam805fd0ac == 0) {
    return 0xfffffff2;
  }
  if (param_1 < 5) {
    *param_2 = param_1;
    iVar1 = param_1 * 0x51c + iVar1;
    param_2[1] = (uint)*(byte *)(iVar1 + 0x118);
    param_2[2] = (uint)*(byte *)(iVar1 + 0x119);
    param_2[3] = (uint)*(byte *)(iVar1 + 0x11a);
    param_2[4] = (uint)*(byte *)(iVar1 + 0x11b);
    param_2[5] = *(int *)(iVar1 + 0x11c);
    param_2[6] = *(int *)(iVar1 + 0x120);
    param_2[7] = *(int *)(iVar1 + 0x124);
    param_2[8] = *(int *)(iVar1 + 0x128);
    param_2[9] = *(int *)(iVar1 + 300);
    param_2[10] = *(int *)(iVar1 + 0x130);
    param_2[0xb] = *(int *)(iVar1 + 0x134);
    param_2[0xc] = *(int *)(iVar1 + 0x138);
    param_2[0xd] = *(int *)(iVar1 + 0x13c);
    param_2[0xe] = *(int *)(iVar1 + 0x140);
    param_2[0xf] = *(int *)(iVar1 + 0x144);
    param_2[0x10] = *(int *)(iVar1 + 0x148);
    param_2[0x11] = *(int *)(iVar1 + 0x14c);
    param_2[0x12] = *(int *)(iVar1 + 0x150);
    param_2[0x13] = (uint)*(byte *)(iVar1 + 0x154);
    param_2[0x14] = (uint)*(byte *)(iVar1 + 0x155);
    param_2[0x15] = (uint)*(byte *)(iVar1 + 0x15a);
    param_2[0x16] = (uint)*(byte *)(iVar1 + 0x15b);
    param_2[0x17] = (uint)*(byte *)(iVar1 + 0x15c);
    param_2[0x18] = (uint)*(byte *)(iVar1 + 0x15d);
    param_2[0x19] = (uint)*(byte *)(iVar1 + 0x15e);
    param_2[0x1a] = (uint)*(byte *)(iVar1 + 0x15f);
    param_2[0x1b] = (uint)*(byte *)(iVar1 + 0x160);
    param_2[0x1c] = (uint)*(byte *)(iVar1 + 0x161);
    param_2[0x1d] = *(int *)(iVar1 + 0x164);
    param_2[0x1e] = *(int *)(iVar1 + 0x168);
    param_2[0x1f] = *(int *)(iVar1 + 0x16c);
    param_2[0x20] = *(int *)(iVar1 + 0x170);
    param_2[0x21] = *(int *)(iVar1 + 0x174);
    param_2[0x22] = *(int *)(iVar1 + 0x178);
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_set_next_buf_start_addr` (@ 802db2f0)

```c

void ark_disp_set_next_buf_start_addr(int param_1,uint param_2)

{
  int iVar1;
  int iVar2;
  uint uVar3;
  code *UNRECOVERED_JUMPTABLE;
  
  iVar1 = iRam805fd0ac;
  iVar2 = param_1 * 0x51c + iRam805fd0ac;
  *(uint *)(iVar2 + 0x110) = param_2;
  uVar3 = *(uint *)(iVar2 + 0x7c);
  if ((param_2 < uVar3) || (uVar3 + *(int *)(param_1 * 0x51c + iVar1 + 0x74) <= param_2)) {
    iVar1 = param_1 * 0x51c + iVar1;
    *(uint *)(iVar1 + 0x10c) = (*(int *)(iVar1 + 0x78) - uVar3) + param_2;
  }
  else {
    iVar1 = param_1 * 0x51c + iVar1;
    *(uint *)(iVar1 + 0x10c) = (*(int *)(iVar1 + 0x78) - uVar3) + param_2;
  }
  if (param_1 < 3) {
    ark_disp_set_osd_data_addr();
  }
  else {
    ark_disp_set_video_data_addr(param_1 + -3,0,0,0,param_2,0,0);
  }
                    /* WARNING: Could not recover jumptable at 0x802db39c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*UNRECOVERED_JUMPTABLE)();
  return;
}


```

## Function: `ark_disp_get_vde_cfg` (@ 802db3a0)

```c

undefined4 ark_disp_get_vde_cfg(uint *param_1)

{
  int iVar1;
  
  if (iRam805fd0ac == 0) {
    return 0xfffffff2;
  }
  if (*param_1 < 5) {
    iVar1 = *param_1 * 0x51c + iRam805fd0ac;
    param_1[1] = (uint)*(byte *)(iVar1 + 0x156);
    param_1[2] = (uint)*(byte *)(iVar1 + 0x157);
    param_1[3] = (uint)*(byte *)(iVar1 + 0x158);
    param_1[4] = (uint)*(byte *)(iVar1 + 0x159);
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_set_vde_cfg` (@ 802db400)

```c

undefined4 ark_disp_set_vde_cfg(uint *param_1)

{
  int iVar1;
  uint uVar2;
  uint uVar3;
  
  iVar1 = iRam805fd0ac;
  if (iRam805fd0ac == 0) {
    return 0xffffffea;
  }
  uVar3 = *param_1;
  if (uVar3 < 5) {
    if ((uint)*(byte *)(uVar3 * 0x51c + iRam805fd0ac + 0x156) != param_1[1]) {
      *(char *)(uVar3 * 0x51c + iRam805fd0ac + 0x156) = (char)param_1[1];
      uVar2 = *param_1;
      if (uVar2 < 3) {
        ark_disp_set_osd_hue(uVar2,param_1[1]);
      }
      else {
        ark_disp_set_video_hue(uVar2 - 3,param_1[1]);
      }
    }
    if ((uint)*(byte *)(uVar3 * 0x51c + iVar1 + 0x157) != param_1[2]) {
      *(char *)(uVar3 * 0x51c + iVar1 + 0x157) = (char)param_1[2];
      uVar2 = *param_1;
      if (uVar2 < 3) {
        ark_disp_set_osd_saturation(uVar2,param_1[2]);
      }
      else {
        ark_disp_set_video_saturation(uVar2 - 3,param_1[2]);
      }
    }
    if ((uint)*(byte *)(uVar3 * 0x51c + iVar1 + 0x158) != param_1[3]) {
      *(char *)(uVar3 * 0x51c + iVar1 + 0x158) = (char)param_1[3];
      uVar2 = *param_1;
      if (uVar2 < 3) {
        ark_disp_set_osd_brightness(uVar2,param_1[3]);
      }
      else {
        ark_disp_set_video_brightness(uVar2 - 3,param_1[3]);
      }
    }
    if ((uint)*(byte *)(uVar3 * 0x51c + iVar1 + 0x159) != param_1[4]) {
      *(char *)(uVar3 * 0x51c + iVar1 + 0x159) = (char)param_1[4];
      uVar3 = *param_1;
      if (uVar3 < 3) {
        ark_disp_set_osd_contrast(uVar3,param_1[4]);
        return 0;
      }
      ark_disp_set_video_contrast(uVar3 - 3,param_1[4]);
      return 0;
    }
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_get_layer_cfg` (@ 802db56c)

```c

undefined4 ark_disp_get_layer_cfg(uint *param_1)

{
  int iVar1;
  
  if (iRam805fd0ac == 0) {
    return 0xffffffea;
  }
  if (*param_1 < 5) {
    iVar1 = *param_1 * 0x51c + iRam805fd0ac;
    param_1[1] = (uint)*(byte *)(iVar1 + 0x118);
    param_1[2] = (uint)*(byte *)(iVar1 + 0x119);
    param_1[3] = (uint)*(byte *)(iVar1 + 0x11a);
    param_1[4] = (uint)*(byte *)(iVar1 + 0x11b);
    param_1[5] = *(uint *)(iVar1 + 0x11c);
    param_1[6] = *(uint *)(iVar1 + 0x120);
    param_1[7] = *(uint *)(iVar1 + 0x124);
    param_1[8] = *(uint *)(iVar1 + 0x128);
    param_1[9] = *(uint *)(iVar1 + 300);
    param_1[10] = *(uint *)(iVar1 + 0x130);
    param_1[0xb] = *(uint *)(iVar1 + 0x134);
    param_1[0xc] = *(uint *)(iVar1 + 0x138);
    param_1[0xd] = *(uint *)(iVar1 + 0x13c);
    param_1[0xe] = *(uint *)(iVar1 + 0x140);
    param_1[0xf] = *(uint *)(iVar1 + 0x144);
    param_1[0x10] = *(uint *)(iVar1 + 0x148);
    param_1[0x11] = *(uint *)(iVar1 + 0x14c);
    param_1[0x12] = *(uint *)(iVar1 + 0x150);
    param_1[0x13] = (uint)*(byte *)(iVar1 + 0x154);
    param_1[0x14] = (uint)*(byte *)(iVar1 + 0x155);
    param_1[0x15] = (uint)*(byte *)(iVar1 + 0x15a);
    param_1[0x16] = (uint)*(byte *)(iVar1 + 0x15b);
    param_1[0x17] = (uint)*(byte *)(iVar1 + 0x15c);
    param_1[0x18] = (uint)*(byte *)(iVar1 + 0x15d);
    param_1[0x19] = (uint)*(byte *)(iVar1 + 0x15e);
    param_1[0x1a] = (uint)*(byte *)(iVar1 + 0x15f);
    param_1[0x1b] = (uint)*(byte *)(iVar1 + 0x160);
    param_1[0x1c] = (uint)*(byte *)(iVar1 + 0x161);
    param_1[0x1d] = *(uint *)(iVar1 + 0x164);
    param_1[0x1e] = *(uint *)(iVar1 + 0x168);
    param_1[0x1f] = *(uint *)(iVar1 + 0x16c);
    param_1[0x20] = *(uint *)(iVar1 + 0x170);
    param_1[0x21] = *(uint *)(iVar1 + 0x174);
    param_1[0x22] = *(uint *)(iVar1 + 0x178);
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_try_layer_cfg` (@ 802db6bc)

```c

undefined4 ark_disp_try_layer_cfg(uint *param_1)

{
  uint uVar1;
  uint uVar2;
  uint uVar3;
  
  uVar1 = *param_1;
  if (4 < uVar1) {
    return 0xffffffea;
  }
  if (iRam805fd0ac == 0) {
    return 0xffffffea;
  }
  if (param_1[5] != *(uint *)(uVar1 * 0x51c + iRam805fd0ac + 0x11c)) {
    return 0xffffffea;
  }
  uVar3 = param_1[8];
  if (uVar3 == 0) {
    return 0xffffffea;
  }
  uVar2 = param_1[9];
  if (uVar2 == 0) {
    return 0xffffffea;
  }
  if (param_1[10] == 0) {
    return 0xffffffea;
  }
  if (param_1[0xb] == 0) {
    return 0xffffffea;
  }
  if (uVar3 < param_1[0x1e] + param_1[0x1d]) {
    return 0xffffffea;
  }
  if (uVar2 < param_1[0x20] + param_1[0x1f]) {
    return 0xffffffea;
  }
  if (uVar1 < 3) {
    switch(param_1[7]) {
    case 0:
    case 1:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 0xb:
    case 0xc:
    case 0xd:
    case 0xe:
      goto code_r0x802db7a4;
    default:
      return 0xffffffea;
    }
  }
  if (0xe < param_1[7] - 2) {
    return 0xffffffea;
  }
  if (((param_1[7] & 0xffffffef) == 1) && ((uVar3 & 7) != 0)) {
    return 0xffffffea;
  }
  if (uVar3 < param_1[0xe]) {
    param_1[0xe] = uVar3;
  }
  if (uVar2 < param_1[0xf]) {
    param_1[0xf] = uVar2;
  }
  if (uVar3 < param_1[0xe] + param_1[0x10]) {
    param_1[0x10] = uVar3 - param_1[0xe];
  }
  if (param_1[0xf] + param_1[0x11] <= uVar2) {
    return 0;
  }
  param_1[0x11] = uVar2 - param_1[0xf];
  return 0;
code_r0x802db7a4:
  if (uVar3 < param_1[10]) {
    param_1[10] = uVar3;
  }
  if (uVar2 < param_1[0xb]) {
    param_1[0xb] = uVar2;
  }
  uVar1 = param_1[10];
  if (uVar3 < uVar1 + param_1[0x10]) {
    param_1[0x10] = uVar3 - uVar1;
  }
  uVar3 = param_1[0xb];
  if (uVar2 < uVar3 + param_1[0x11]) {
    param_1[0x11] = uVar2 - uVar3;
  }
  param_1[0xe] = uVar1;
  param_1[0xf] = uVar3;
  return 0;
}


```

## Function: `ark_disp_set_layer_cfg` (@ 802db8d4)

```c

undefined4 ark_disp_set_layer_cfg(uint *param_1)

{
  undefined4 uVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  int iVar5;
  uint uVar6;
  
  iVar4 = iRam805fd0ac;
  if (iRam805fd0ac == 0) {
    uVar1 = 0xffffffea;
  }
  else {
    uVar6 = *param_1;
    if (uVar6 < 5) {
      if (param_1[5] == *(uint *)(uVar6 * 0x51c + iRam805fd0ac + 0x11c)) {
        if (uVar6 < 3) {
          switch(param_1[7]) {
          case 0:
            iVar5 = 8;
            uVar1 = 0;
            break;
          case 1:
            iVar5 = 0x18;
            uVar1 = 1;
            break;
          default:
            return 0xffffffea;
          case 4:
            iVar5 = 0x10;
            uVar1 = 2;
            break;
          case 5:
            iVar5 = 0x18;
            uVar1 = 3;
            break;
          case 6:
            iVar5 = 0x10;
            uVar1 = 4;
            break;
          case 7:
            iVar5 = 0x10;
            uVar1 = 5;
            break;
          case 8:
            iVar5 = 0x20;
            uVar1 = 6;
            break;
          case 9:
            iVar5 = 0x18;
            uVar1 = 7;
            break;
          case 10:
            iVar5 = 0x10;
            uVar1 = 8;
            break;
          case 0xb:
            iVar5 = 0x19;
            uVar1 = 9;
            break;
          case 0xc:
            iVar5 = 0x1c;
            uVar1 = 10;
            break;
          case 0xd:
            iVar5 = 0x12;
            uVar1 = 0xb;
            break;
          case 0xe:
            iVar5 = 0x13;
            uVar1 = 0xc;
          }
          iVar3 = uVar6 * 0x51c + iRam805fd0ac;
          *(uint *)(iVar3 + 0x124) = param_1[7];
          *(bool *)(iVar3 + 0x118) = param_1[1] != 0;
          *(uint *)(iVar3 + 0x120) = param_1[6];
          *(uint *)(iVar3 + 0x128) = param_1[8];
          *(uint *)(iVar3 + 300) = param_1[9];
          *(uint *)(iVar3 + 0x130) = param_1[10];
          *(uint *)(iVar3 + 0x134) = param_1[0xb];
          *(uint *)(iVar3 + 0x138) = param_1[0xc];
          *(uint *)(iVar3 + 0x13c) = param_1[0xd];
          *(uint *)(iVar3 + 0x140) = param_1[0xe];
          *(uint *)(iVar3 + 0x144) = param_1[0xf];
          *(uint *)(iVar3 + 0x148) = param_1[0x10];
          *(uint *)(iVar3 + 0x14c) = param_1[0x11];
          *(char *)(iVar3 + 0x155) = (char)param_1[0x14];
          *(bool *)(iVar3 + 0x11a) = param_1[3] != 0;
          *(bool *)(iVar3 + 0x11b) = param_1[4] != 0;
          *(char *)(iVar3 + 0x154) = (char)param_1[0x13];
          *(bool *)(iVar3 + 0x15a) = param_1[0x15] != 0;
          *(char *)(iVar3 + 0x15b) = (char)param_1[0x16];
          *(char *)(iVar3 + 0x15c) = (char)param_1[0x17];
          *(char *)(iVar3 + 0x15d) = (char)param_1[0x18];
          *(char *)(iVar3 + 0x15e) = (char)param_1[0x19];
          *(char *)(iVar3 + 0x15f) = (char)param_1[0x1a];
          *(char *)(iVar3 + 0x160) = (char)param_1[0x1b];
          *(char *)(iVar3 + 0x161) = (char)param_1[0x1c];
          *(uint *)(iVar3 + 0x164) = param_1[0x1d];
          *(uint *)(iVar3 + 0x168) = param_1[0x1e];
          *(uint *)(iVar3 + 0x16c) = param_1[0x1f];
          *(uint *)(iVar3 + 0x170) = param_1[0x20];
          *(uint *)(iVar3 + 0x174) = param_1[0x21];
          *(uint *)(iVar3 + 0x178) = param_1[0x22];
          *(bool *)(iVar3 + 0x119) = param_1[2] != 0;
          *(undefined4 *)(iVar3 + 0x17c) = uVar1;
          *(int *)(iVar3 + 0x180) = iVar5;
          *(uint *)(iVar3 + 0x150) = (uint)(*(int *)(iVar3 + 0x128) * iVar5) >> 3;
          ark_disp_set_osd_source_size
                    (uVar6,*(undefined4 *)(iVar3 + 0x130),*(undefined4 *)(iVar3 + 0x134));
          ark_disp_set_osd_layer_size
                    (uVar6,*(undefined4 *)(iVar3 + 0x130),*(undefined4 *)(iVar3 + 0x134));
          ark_disp_set_osd_layer_position
                    (uVar6,*(undefined4 *)(iVar3 + 0x138),*(undefined4 *)(iVar3 + 0x13c));
          ark_disp_set_osd_layer_size
                    (uVar6,*(undefined4 *)(iVar3 + 0x140),*(undefined4 *)(iVar3 + 0x144));
          ark_disp_set_osd_win_point
                    (uVar6,*(undefined4 *)(iVar3 + 0x148),*(undefined4 *)(iVar3 + 0x14c));
          ark_disp_set_osd_alpha(uVar6,*(undefined1 *)(iVar3 + 0x155));
          if (*(char *)(iVar3 + 0x11a) == '\0') {
            ark_disp_set_osd_alpha_blend_en_lcd(uVar6,0);
            ark_disp_set_osd_alpha_blend_en_tvenc(uVar6,0);
          }
          else if (*(int *)(iVar3 + 0x120) == 0) {
            ark_disp_set_osd_alpha_blend_en_lcd(uVar6,1);
            ark_disp_set_osd_alpha_blend_en_tvenc(uVar6,0);
          }
          else {
            ark_disp_set_osd_alpha_blend_en_lcd(uVar6,0);
            ark_disp_set_osd_alpha_blend_en_tvenc(uVar6,1);
          }
          iVar4 = uVar6 * 0x51c + iVar4;
          ark_disp_set_osd_per_pix_alpha_blend_en_lcd(uVar6,*(undefined1 *)(iVar4 + 0x11b));
          ark_disp_set_osd_per_pix_alpha_blend_en_tvenc(uVar6,*(undefined1 *)(iVar4 + 0x11b));
          ark_disp_set_osd_blend_mode_lcd(uVar6,*(undefined1 *)(iVar4 + 0x154));
          ark_disp_set_osd_blend_mode_tvenc(uVar6,*(undefined1 *)(iVar4 + 0x154));
          ark_disp_set_osd_colorkey
                    (uVar6,*(undefined1 *)(iVar4 + 0x15a),*(undefined1 *)(iVar4 + 0x15b),
                     *(undefined1 *)(iVar4 + 0x15c),*(undefined1 *)(iVar4 + 0x15d));
          ark_disp_set_osd_colorkey_thld
                    (uVar6,*(undefined1 *)(iVar4 + 0x15e),*(undefined1 *)(iVar4 + 0x15f),
                     *(undefined1 *)(iVar4 + 0x160));
          ark_disp_set_osd_priority_lcd(uVar6,*(undefined1 *)(iVar4 + 0x161));
          ark_disp_set_osd_priority_tvenc(uVar6,*(undefined1 *)(iVar4 + 0x161));
          ark_disp_set_osd_layer_cut
                    (uVar6,*(undefined4 *)(iVar4 + 0x164),*(undefined4 *)(iVar4 + 0x168),
                     *(undefined4 *)(iVar4 + 0x16c),*(undefined4 *)(iVar4 + 0x170));
        }
        else {
          iVar5 = uVar6 - 3;
          switch(param_1[7]) {
          case 2:
            iVar3 = 0x10;
            uVar1 = 0;
            break;
          case 3:
            iVar3 = 0xc;
            uVar1 = 1;
            break;
          case 4:
            iVar3 = 0x10;
            uVar1 = 2;
            break;
          case 5:
            iVar3 = 0x18;
            uVar1 = 3;
            break;
          case 6:
            iVar3 = 0x10;
            uVar1 = 4;
            break;
          case 7:
            iVar3 = 0x10;
            uVar1 = 5;
            break;
          case 8:
            iVar3 = 0x20;
            uVar1 = 6;
            break;
          case 9:
            iVar3 = 0x18;
            uVar1 = 7;
            break;
          case 10:
            iVar3 = 0x10;
            uVar1 = 8;
            break;
          case 0xb:
            iVar3 = 0x19;
            uVar1 = 9;
            break;
          case 0xc:
            iVar3 = 0x1c;
            uVar1 = 10;
            break;
          case 0xd:
            iVar3 = 0x12;
            uVar1 = 0xb;
            break;
          case 0xe:
            iVar3 = 0x13;
            uVar1 = 0xc;
            break;
          case 0xf:
            iVar3 = 0x10;
            uVar1 = 0x10;
            break;
          case 0x10:
            iVar3 = 0xc;
            uVar1 = 0x11;
            break;
          default:
            return 0xffffffea;
          }
          iVar2 = uVar6 * 0x51c + iRam805fd0ac;
          *(uint *)(iVar2 + 0x124) = param_1[7];
          *(bool *)(iVar2 + 0x118) = param_1[1] != 0;
          *(uint *)(iVar2 + 0x120) = param_1[6];
          *(uint *)(iVar2 + 0x128) = param_1[8];
          *(uint *)(iVar2 + 300) = param_1[9];
          *(uint *)(iVar2 + 0x130) = param_1[10];
          *(uint *)(iVar2 + 0x134) = param_1[0xb];
          *(uint *)(iVar2 + 0x138) = param_1[0xc];
          *(uint *)(iVar2 + 0x13c) = param_1[0xd];
          *(uint *)(iVar2 + 0x140) = param_1[0xe];
          *(uint *)(iVar2 + 0x144) = param_1[0xf];
          *(uint *)(iVar2 + 0x148) = param_1[0x10];
          *(uint *)(iVar2 + 0x14c) = param_1[0x11];
          *(char *)(iVar2 + 0x155) = (char)param_1[0x14];
          *(bool *)(iVar2 + 0x11a) = param_1[3] != 0;
          *(bool *)(iVar2 + 0x11b) = param_1[4] != 0;
          *(char *)(iVar2 + 0x154) = (char)param_1[0x13];
          *(bool *)(iVar2 + 0x15a) = param_1[0x15] != 0;
          *(char *)(iVar2 + 0x15b) = (char)param_1[0x16];
          *(char *)(iVar2 + 0x15c) = (char)param_1[0x17];
          *(char *)(iVar2 + 0x15d) = (char)param_1[0x18];
          *(char *)(iVar2 + 0x15e) = (char)param_1[0x19];
          *(char *)(iVar2 + 0x15f) = (char)param_1[0x1a];
          *(char *)(iVar2 + 0x160) = (char)param_1[0x1b];
          *(char *)(iVar2 + 0x161) = (char)param_1[0x1c];
          *(uint *)(iVar2 + 0x164) = param_1[0x1d];
          *(uint *)(iVar2 + 0x168) = param_1[0x1e];
          *(uint *)(iVar2 + 0x16c) = param_1[0x1f];
          *(uint *)(iVar2 + 0x170) = param_1[0x20];
          *(uint *)(iVar2 + 0x174) = param_1[0x21];
          *(uint *)(iVar2 + 0x178) = param_1[0x22];
          *(bool *)(iVar2 + 0x119) = param_1[2] != 0;
          *(undefined4 *)(iVar2 + 0x17c) = uVar1;
          *(int *)(iVar2 + 0x180) = iVar3;
          if (iVar3 == 0xc) {
            iVar3 = uVar6 * 0x51c + iVar4;
            *(undefined4 *)(iVar3 + 0x150) = *(undefined4 *)(iVar3 + 0x128);
          }
          else {
            iVar2 = uVar6 * 0x51c + iVar4;
            *(uint *)(iVar2 + 0x150) = (uint)(*(int *)(iVar2 + 0x128) * iVar3) >> 3;
          }
          iVar3 = uVar6 * 0x51c + iVar4;
          ark_disp_set_video_format
                    (iVar5,uVar1,*(undefined4 *)(iVar3 + 0x174),*(undefined4 *)(iVar3 + 0x178),0);
          ark_disp_set_video_source_size
                    (iVar5,*(undefined4 *)(iVar3 + 0x128),*(undefined4 *)(iVar3 + 300));
          ark_disp_set_video_layer_size
                    (iVar5,*(undefined4 *)(iVar3 + 0x130),*(undefined4 *)(iVar3 + 0x134));
          ark_disp_set_video_layer_position
                    (iVar5,*(undefined4 *)(iVar3 + 0x138),*(undefined4 *)(iVar3 + 0x13c));
          ark_disp_set_video_win_size
                    (iVar5,*(undefined4 *)(iVar3 + 0x140),*(undefined4 *)(iVar3 + 0x144));
          ark_disp_set_video_win_point
                    (iVar5,*(undefined4 *)(iVar3 + 0x148),*(undefined4 *)(iVar3 + 0x14c));
          ark_disp_set_video_alpha(iVar5,*(undefined1 *)(iVar3 + 0x155));
          if (*(char *)(iVar3 + 0x11a) == '\0') {
            ark_disp_set_video_alpha_blend_en_lcd(iVar5,0);
            ark_disp_set_video_alpha_blend_en_tvenc(iVar5,0);
          }
          else if (*(int *)(iVar3 + 0x120) == 0) {
            ark_disp_set_video_alpha_blend_en_lcd(iVar5,1);
            ark_disp_set_video_alpha_blend_en_tvenc(iVar5,0);
          }
          else {
            ark_disp_set_video_alpha_blend_en_lcd(iVar5,0);
            ark_disp_set_video_alpha_blend_en_tvenc(iVar5,1);
          }
          iVar4 = uVar6 * 0x51c + iVar4;
          ark_disp_set_video_per_pix_alpha_blend_en_lcd(iVar5,*(undefined1 *)(iVar4 + 0x11b));
          ark_disp_set_video_per_pix_alpha_blend_en_tvenc(iVar5,*(undefined1 *)(iVar4 + 0x11b));
          ark_disp_set_video_blend_mode_lcd(iVar5,*(undefined1 *)(iVar4 + 0x154));
          ark_disp_set_video_blend_mode_tvenc(iVar5,*(undefined1 *)(iVar4 + 0x154));
          ark_disp_set_video_colorkey
                    (iVar5,*(undefined1 *)(iVar4 + 0x15a),*(undefined1 *)(iVar4 + 0x15b),
                     *(undefined1 *)(iVar4 + 0x15c),*(undefined1 *)(iVar4 + 0x15d));
          ark_disp_set_video_colorkey_thld
                    (iVar5,*(undefined1 *)(iVar4 + 0x15e),*(undefined1 *)(iVar4 + 0x15f),
                     *(undefined1 *)(iVar4 + 0x160));
          ark_disp_set_video_priority_lcd(iVar5,*(undefined1 *)(iVar4 + 0x161));
          ark_disp_set_video_priority_tvenc(iVar5,*(undefined1 *)(iVar4 + 0x161));
          ark_disp_set_video_layer_cut
                    (iVar5,*(undefined4 *)(iVar4 + 0x164),*(undefined4 *)(iVar4 + 0x168),
                     *(undefined4 *)(iVar4 + 0x16c),*(undefined4 *)(iVar4 + 0x170));
        }
        ark_disp_set_layer_en(*param_1,param_1[1]);
        ark_disp_sync_other_cfg_to_fb_info(*param_1,iRam805fd0ac);
        uVar1 = 0;
      }
      else {
        uVar1 = 0xffffffea;
      }
    }
    else {
      uVar1 = 0xffffffea;
    }
  }
  return uVar1;
}


```

## Function: `ark_disp_get_lcd_cfg` (@ 802dc0e8)

```c

undefined4 ark_disp_get_lcd_cfg(uint *param_1)

{
  int iVar1;
  
  iVar1 = iRam805fd0ac;
  if (iRam805fd0ac != 0) {
    *param_1 = (uint)*(byte *)(iRam805fd0ac + 0x19d4);
    param_1[1] = *(uint *)(iVar1 + 0x19d8);
    param_1[2] = (uint)*(byte *)(iVar1 + 0x19dc);
    param_1[3] = (uint)*(byte *)(iVar1 + 0x19dd);
    param_1[4] = (uint)*(byte *)(iVar1 + 0x19de);
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_set_lcd_cfg` (@ 802dc138)

```c

undefined4 ark_disp_set_lcd_cfg(int *param_1)

{
  int iVar1;
  int iVar2;
  undefined4 uVar3;
  
  iVar2 = iRam805fd0ac;
  if (iRam805fd0ac == 0) {
    uVar3 = 0xffffffff;
  }
  else {
    iVar1 = ark_disp_set_lcd_panel_type(param_1[1]);
    if (iVar1 == 0) {
      ark_disp_set_lcd_en(*param_1);
      ark_disp_set_lcd_backcolor((char)param_1[2],(char)param_1[3],(char)param_1[4]);
      *(bool *)(iVar2 + 0x19d4) = *param_1 != 0;
      *(int *)(iVar2 + 0x19d8) = param_1[1];
      *(char *)(iVar2 + 0x19dc) = (char)param_1[2];
      *(char *)(iVar2 + 0x19dd) = (char)param_1[3];
      *(char *)(iVar2 + 0x19de) = (char)param_1[4];
      iVar2 = 0;
      do {
        ark_disp_set_layer_en(iVar2,*(undefined1 *)(iVar2 * 0x51c + iRam805fd0ac + 0x118));
        iVar2 = iVar2 + 1;
      } while (iVar2 != 5);
      uVar3 = 0;
    }
    else {
      uVar3 = 0xffffffff;
    }
  }
  return uVar3;
}


```

## Function: `ark_disp_get_tvenc_cfg` (@ 802dc1f8)

```c

undefined4 ark_disp_get_tvenc_cfg(uint *param_1)

{
  int iVar1;
  
  iVar1 = iRam805fd0ac;
  if (iRam805fd0ac != 0) {
    *param_1 = (uint)*(byte *)(iRam805fd0ac + 0x19e0);
    param_1[1] = *(uint *)(iVar1 + 0x19e4);
    param_1[2] = (uint)*(byte *)(iVar1 + 0x19e8);
    param_1[3] = (uint)*(byte *)(iVar1 + 0x19e9);
    param_1[4] = (uint)*(byte *)(iVar1 + 0x19ea);
    return 0;
  }
  return 0xffffffff;
}


```

## Function: `ark_disp_set_layer_priority_lcd` (@ 802dc248)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined4
ark_disp_set_layer_priority_lcd(int param_1,int param_2,int param_3,int param_4,int param_5)

{
  int iVar1;
  
  iVar1 = iRam805fd0ac;
  if (iRam805fd0ac == 0) {
    printk(&UNK_80530028,_UNK_802dc30c,0x59f);
    return 0xfffffff2;
  }
  if (param_4 + param_5 + param_1 + param_2 + param_3 == 10) {
    ark_disp_set_osd_priority_lcd(0,param_1,param_3,0x805fd094,param_4);
    ark_disp_set_osd_priority_lcd(1,param_2);
    ark_disp_set_osd_priority_lcd(2,param_3);
    ark_disp_set_video_priority_lcd(0,param_4);
    ark_disp_set_video_priority_lcd(1,param_5);
    *(char *)(iVar1 + 0x161) = (char)param_1;
    *(char *)(iVar1 + 0x67d) = (char)param_2;
    *(char *)(iVar1 + 0xb99) = (char)param_3;
    *(char *)(iVar1 + 0x10b5) = (char)param_4;
    *(char *)(iVar1 + 0x15d1) = (char)param_5;
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_set_layer_priority_tvenc` (@ 802dc310)

```c

undefined4
ark_disp_set_layer_priority_tvenc(int param_1,int param_2,int param_3,int param_4,int param_5)

{
  int iVar1;
  
  iVar1 = iRam805fd0ac;
  if (iRam805fd0ac == 0) {
    return 0xfffffff2;
  }
  if (param_4 + param_5 + param_1 + param_2 + param_3 == 10) {
    ark_disp_set_osd_priority_tvenc(0,param_1,param_3,0x805fd094,param_4);
    ark_disp_set_osd_priority_tvenc(1,param_2);
    ark_disp_set_osd_priority_tvenc(2,param_3);
    ark_disp_set_video_priority_tvenc(0,param_4);
    ark_disp_set_video_priority_tvenc(1,param_5);
    *(char *)(iVar1 + 0x161) = (char)param_1;
    *(char *)(iVar1 + 0x67d) = (char)param_2;
    *(char *)(iVar1 + 0xb99) = (char)param_3;
    *(char *)(iVar1 + 0x10b5) = (char)param_4;
    *(char *)(iVar1 + 0x15d1) = (char)param_5;
    return 0;
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_reg_check` (@ 802dc3c0)

```c

undefined4 ark_disp_reg_check(int param_1)

{
  uint uVar1;
  undefined4 uVar2;
  int iVar3;
  int iVar4;
  
  uVar2 = 0;
  iVar3 = 0;
  do {
    if (iVar3 < 3) {
      uVar1 = ark_disp_get_osd_hue(iVar3);
      if (*(byte *)(param_1 + 0x156) != uVar1) {
        uVar2 = 0xffffffea;
      }
      uVar1 = ark_disp_get_osd_saturation(iVar3);
      if (*(byte *)(param_1 + 0x157) != uVar1) {
        uVar2 = 0xffffffea;
      }
      uVar1 = ark_disp_get_osd_brightness(iVar3);
      if (*(byte *)(param_1 + 0x158) != uVar1) {
        uVar2 = 0xffffffea;
      }
      uVar1 = ark_disp_get_osd_contrast(iVar3);
      if (*(byte *)(param_1 + 0x159) != uVar1) {
        uVar2 = 0xffffffea;
      }
    }
    else {
      iVar4 = iVar3 + -3;
      uVar1 = ark_disp_get_video_hue(iVar4);
      if (*(byte *)(param_1 + 0x156) != uVar1) {
        uVar2 = 0xffffffea;
      }
      uVar1 = ark_disp_get_video_saturation(iVar4);
      if (*(byte *)(param_1 + 0x157) != uVar1) {
        uVar2 = 0xffffffea;
      }
      uVar1 = ark_disp_get_video_brightness(iVar4);
      if (*(byte *)(param_1 + 0x158) != uVar1) {
        uVar2 = 0xffffffea;
      }
      uVar1 = ark_disp_get_video_contrast(iVar4);
      if (*(byte *)(param_1 + 0x159) != uVar1) {
        uVar2 = 0xffffffea;
      }
    }
    iVar3 = iVar3 + 1;
    param_1 = param_1 + 0x51c;
  } while (iVar3 != 5);
  return uVar2;
}


```

## Function: `ark_disp_select_itu656_pad` (@ 802dc49c)

```c

void ark_disp_select_itu656_pad(void)

{
  uRamf63001ec = uRamf63001ec | 0x1ff0000;
  uRamf63001e8 = uRamf63001e8 & 0xffffff0f | 0x50;
  return;
}


```

## Function: `ark_disp_config_tvenc_itu656_direct_in` (@ 802dc4c8)

```c

void ark_disp_config_tvenc_itu656_direct_in(void)

{
  uRamf68003d0 = uRam805eed48;
  uRamf68003fc = uRam805eed54 | 0x43000000 | iRam805eed4c << 0x10 | iRam805eed50 << 8;
  uRamf68003d4 = iRam805eed5c << 0x10 | iRam805eed58 << 0x18 | uRam805eed64 | iRam805eed60 << 8;
  uRamf68003d8 = uRam805eed6c | iRam805eed68 << 0x10;
  uRamf68003dc = uRam805eed74 | iRam805eed70 << 0x10;
  uRamf68003e0 = uRam805eed7c | iRam805eed78 << 0x10;
  uRamf68003e4 = iRam805eed84 << 0xc | iRam805eed80 << 0x10 | uRam805eed98 | iRam805eed88 << 0xb |
                 iRam805eed8c << 10 | iRam805eed90 << 9 | iRam805eed94 << 8;
  uRamf68003e8 = iRam805eeda0 << 0x10 | iRam805eed9c << 0x18 | uRam805eeda8 | iRam805eeda4 << 8;
  uRamf68003ec = uRam805eedb0 | iRam805eedac << 0x10;
  uRamf68003f0 = uRam805eedb8 | iRam805eedb4 << 0x10;
  uRamf68003f4 = uRam805eedc0 | iRam805eedbc << 0x10;
  uRamf68003f8 = iRam805eedc8 << 0xc | iRam805eedc4 << 0x10 | uRam805eeddc | iRam805eedcc << 0xb |
                 iRam805eedd0 << 10 | iRam805eedd4 << 9 | iRam805eedd8 << 8;
  return;
}


```

## Function: `ark_disp_set_lcd_switch_to_itu656_timing` (@ 802dc620)

```c

void ark_disp_set_lcd_switch_to_itu656_timing(void)

{
  uRamf6800320 = uRamf6800320 | 0x800;
  return;
}


```

## Function: `ark_disp_set_lcd_switch_to_normal_timing` (@ 802dc638)

```c

void ark_disp_set_lcd_switch_to_normal_timing(void)

{
  uRamf6800320 = uRamf6800320 & 0xfffff7ff;
  return;
}


```

## Function: `ark_disp_set_tvenc_switch_to_itu656_timing` (@ 802dc650)

```c

void ark_disp_set_tvenc_switch_to_itu656_timing(void)

{
  uRamf68002b0 = uRamf68002b0 | 0x800;
  return;
}


```

## Function: `ark_disp_set_tvenc_switch_to_normal_timing` (@ 802dc668)

```c

void ark_disp_set_tvenc_switch_to_normal_timing(void)

{
  uRamf68002b0 = uRamf68002b0 & 0xfffff7ff;
  return;
}


```

## Function: `ark_disp_set_itu656in_status` (@ 802dc680)

```c

void ark_disp_set_itu656in_status(int param_1)

{
  *(bool *)(iRam805fd0ac + 0x1a92) = param_1 != 0;
  return;
}


```

## Function: `ark_disp_set_backlight` (@ 802dc6a0)

```c

void ark_disp_set_backlight(int param_1)

{
  int iVar1;
  
  iVar1 = *(int *)(&UNK_805e6184 + iRam805fd094 * 0x78);
  if (iVar1 == 0 || iVar1 == 6) {
    if (param_1 == 0) {
      uRamf6500044 = uRamf6500044 & 0xfffdffff;
    }
    else {
      uRamf6500044 = uRamf6500044 | 0x20000;
    }
    return;
  }
  if (iVar1 == 5) {
    if (param_1 == 0) {
      pwm_disable_id(3);
      return;
    }
    pwm_enable_id(3);
    return;
  }
  return;
}


```

## Function: `ark_disp_set_itu656in_en` (@ 802dc714)

```c

int ark_disp_set_itu656in_en(int param_1)

{
  int iVar1;
  int iVar2;
  
  iVar1 = iRam805fd094;
  if (param_1 == 0) {
    if (*(char *)(iRam805fd0ac + 0x1a92) != '\0') {
      ark_disp_set_backlight(0);
      ark_disp_set_video_en_lcd(1,0);
      uRamf680017c = uRamf680017c & 0xfffff9ff;
      ark_disp_set_lcd_switch_to_normal_timing();
      ark_itu656_stop();
      ark_disp_set_osd_video_en(iRam805fd0ac + 0x48,1);
      *(undefined1 *)(iRam805fd0ac + 0x1a92) = 0;
      iVar1 = 100;
      do {
        __const_udelay(0x66665b0);
        iVar1 = iVar1 + -1;
      } while (iVar1 != 0);
      ark_disp_set_backlight(1);
      return 0;
    }
    return 0;
  }
  if (*(char *)(iRam805fd0ac + 0x1a92) == '\0') {
    ark_disp_set_backlight(0);
    ark_disp_select_itu656_pad();
    ark_disp_config_tvenc_itu656_direct_in();
    ark_disp_set_lcd_switch_to_itu656_timing();
    uRamf680017c = uRamf680017c | 0x600;
    ark_disp_set_video_layer_size
              (1,*(undefined4 *)(&UNK_805e6190 + iVar1 * 0x78),
               *(undefined4 *)(&UNK_805e6194 + iVar1 * 0x78));
    ark_disp_set_video_win_size(1,0x2d0,0x120);
    uRamf6800354 = uRamf6800354 | 0x80;
    iVar1 = ark_itu656_direct_data_to_lcd_start();
    if (iVar1 == 0) {
      *(undefined1 *)(iRam805fd0ac + 0x1a92) = 1;
    }
    ark_disp_set_video_en_lcd(1,1);
    iVar2 = 100;
    do {
      __const_udelay(0x66665b0);
      iVar2 = iVar2 + -1;
    } while (iVar2 != 0);
    ark_disp_set_backlight(1);
    return iVar1;
  }
  return 0;
}


```

## Function: `ark_disp_intr_handler` (@ 802dc8c0)

```c

undefined4 ark_disp_intr_handler(undefined4 param_1,int param_2)

{
  int iVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  undefined4 *puVar5;
  uint uVar6;
  uint uVar7;
  int *piVar8;
  int *piVar9;
  undefined *puVar10;
  
  uVar6 = uRamf6800180;
  iVar1 = iRam805fd094;
  puVar10 = &UNK_805e6184 + iRam805fd094 * 0x78;
  uRamf6800180 = 0x100;
  if (*(int *)(&UNK_805e61c0 + iRam805fd094 * 0x78) == 0x1f ||
      *(int *)(&UNK_805e61c0 + iRam805fd094 * 0x78) == 0) {
    if (*(int *)(&UNK_805e6188 + iRam805fd094 * 0x78) < 4) {
      if ((uVar6 & 1) == 0) {
        uVar7 = 1;
        goto code_r0x802dcdd4;
      }
code_r0x802dc9f8:
      iVar3 = iRam805fd0ac;
      *(undefined4 *)(iRam805fd0ac + 0x1c9c) = 1;
      __wake_up(iVar3 + 0x1c94,1,1,0);
code_r0x802dca24:
      if (*(int *)(&UNK_805e61c0 + iVar1 * 0x78) != 0x1f &&
          *(int *)(&UNK_805e61c0 + iVar1 * 0x78) != 0) {
        iVar3 = is_interlace_tvout(puVar10);
        if (iVar3 == 0) goto code_r0x802dcc40;
        goto code_r0x802dca54;
      }
      if (*(int *)(&UNK_805e6188 + iVar1 * 0x78) < 4) {
        uVar7 = 1;
        goto code_r0x802dcdd4;
      }
    }
    else {
      iVar3 = is_interlace_tvenc(puVar10);
      if (iVar3 == 0) {
        uVar7 = 8;
      }
      else {
        uVar7 = 0x80;
      }
      if ((uVar7 & uVar6) != 0) goto code_r0x802dc9f8;
    }
    iVar3 = is_interlace_tvenc(puVar10);
    if (iVar3 == 0) {
      uVar7 = 8;
    }
    else {
      uVar7 = 0x80;
    }
    goto code_r0x802dcdd4;
  }
  iVar2 = is_interlace_tvout(puVar10);
  iVar3 = iRam805fd0ac;
  if (iVar2 == 0) {
    if ((uVar6 & 8) != 0) {
      *(undefined4 *)(iRam805fd0ac + 0x1ca0) = 1;
      __wake_up(iVar3 + 0x1c94,1,1,0);
      goto code_r0x802dc988;
    }
    if ((uVar6 & 1) != 0) goto code_r0x802dc990;
code_r0x802dcc40:
    if ((uVar6 & 8) == 0) {
      uVar7 = 1;
    }
    else {
      if (*(int *)(param_2 + 0x14ec) == 0) {
        if (*(int *)(param_2 + 0x1c84) == 0) {
          if (iRam805fd0b0 == 0) {
            uVar7 = 1;
          }
          else if (*(int *)(param_2 + 0x598) == 0) {
            iVar3 = param_2;
            do {
              if (*(int *)(iVar3 + 0xab4) != 0) goto code_r0x802dcd0c;
              iVar3 = iVar3 + 0x51c;
            } while (iVar3 != param_2 + 0x1470);
            uVar7 = 1;
          }
          else {
code_r0x802dcd0c:
            ark_disp_set_video_data_addr(0,0x11,0,0,iRam805fd0b0,uRam805fd0b8,0);
            iRam805fd0b0 = 0;
            uRam805fd0b8 = 0;
            uVar7 = 1;
          }
          goto code_r0x802dcdd4;
        }
      }
      else if (*(int *)(param_2 + 0x1c84) == 0) {
        if (iRam805fd0b0 == 0) {
          uVar7 = 1;
        }
        else {
          ark_disp_set_video_data_addr(0,2,0,0,iRam805fd0b0,0,0);
          iRam805fd0b0 = 0;
          uVar7 = 1;
        }
        goto code_r0x802dcdd4;
      }
      if (iRam805fd0b4 == 0) {
        uVar7 = 1;
      }
      else {
        iRamf6800054 = iRam805fd0b4;
        iRam805fd0b4 = 0;
        uVar7 = 1;
      }
    }
    goto code_r0x802dcdd4;
  }
  if ((uVar6 & 0x80) != 0) {
    *(undefined4 *)(iRam805fd0ac + 0x1ca0) = 1;
    __wake_up(iVar3 + 0x1c94,1,1,0);
code_r0x802dc988:
    if ((uVar6 & 1) != 0) goto code_r0x802dc990;
    goto code_r0x802dca24;
  }
  if ((uVar6 & 1) != 0) {
code_r0x802dc990:
    iVar3 = iRam805fd0ac;
    *(undefined4 *)(iRam805fd0ac + 0x1c9c) = 1;
    __wake_up(iVar3 + 0x1c94,1,1,0);
    goto code_r0x802dca24;
  }
code_r0x802dca54:
  if ((uVar6 & 0x80) != 0) {
    if (*(int *)(param_2 + 0x14ec) == 0) {
      if (*(int *)(param_2 + 0x1c84) != 0) goto code_r0x802dcb5c;
      if (iRam805fd0b0 != 0) {
        if (*(int *)(param_2 + 0x598) == 0) {
          iVar3 = param_2;
          do {
            if (*(int *)(iVar3 + 0xab4) != 0) goto code_r0x802dcb10;
            iVar3 = iVar3 + 0x51c;
          } while (iVar3 != param_2 + 0x1470);
        }
        else {
code_r0x802dcb10:
          ark_disp_set_video_data_addr(0,0x11,0,0,iRam805fd0b0,uRam805fd0b8,0);
          iRam805fd0b0 = 0;
          uRam805fd0b8 = 0;
        }
      }
    }
    else if (*(int *)(param_2 + 0x1c84) == 0) {
      if (iRam805fd0b0 != 0) {
        ark_disp_set_video_data_addr(0,2,0,0,iRam805fd0b0,0,0);
        iRam805fd0b0 = 0;
      }
    }
    else {
code_r0x802dcb5c:
      if (iRam805fd0b4 != 0) {
        iRamf6800054 = iRam805fd0b4;
        iRam805fd0b4 = 0;
      }
    }
  }
  if ((uVar6 & 8) == 0) {
    uVar7 = 1;
  }
  else {
    if (((uVar6 & 0x40) != 0) && (iRam805fd098 != 0)) {
      ark_disp_set_video_data_addr(0,2,0,0,iRam805fd098,0,0);
      iRam805fd098 = 0;
    }
    if ((uVar6 & 0x80) == 0) {
      uVar7 = 1;
    }
    else if (iRam805fd09c == 0) {
      uVar7 = 1;
    }
    else {
      ark_disp_set_video_data_addr(0,2,0,0,iRam805fd09c,0,0);
      iRam805fd09c = 0;
      uVar7 = 1;
    }
  }
code_r0x802dcdd4:
  if ((uVar7 & uVar6) != 0) {
    ark_itu656_display_int_handler();
    iVar3 = 0;
    do {
      iVar2 = iVar3;
      if (*(int *)(iVar3 * 0x51c + param_2 + 0x88) == 0) {
        disableIRQinterrupts();
        iVar4 = iVar3 * 0x51c + param_2;
        uVar6 = *(uint *)(iVar4 + 0xfc);
        if (uVar6 < *(uint *)(iVar4 + 0xf8)) {
          uVar6 = uVar6 & 3;
          iVar4 = param_2 + iVar3 * 0x51c + (uVar6 + 3) * 0x10;
          iRam805fd0b0 = *(int *)(iVar4 + 0x88);
          uRam805fd0b8 = *(undefined4 *)(iVar4 + 0x8c);
          if (iVar3 < 3) {
            iVar4 = iRam805fd0b0;
            if (iRam805fd0b0 == 0) {
              iVar4 = *(int *)(iVar3 * 0x51c + param_2 + 0xb4);
            }
            ark_disp_set_osd_data_addr(iVar3,iVar4);
          }
          else {
            iVar4 = iVar3 * 0x51c + param_2;
            ark_disp_set_video_data_addr
                      (iVar3 + -3,*(undefined4 *)(iVar4 + 0x1b4),*(undefined4 *)(iVar4 + 0x168),
                       *(undefined4 *)(iVar4 + 0x16c),iRam805fd0b0,uRam805fd0b8,
                       *(undefined4 *)(param_2 + iVar3 * 0x51c + (uVar6 + 2) * 0x10 + 0xa0));
          }
          iVar4 = iVar3 * 0x51c + param_2;
          *(int *)(iVar4 + 0xfc) = *(int *)(iVar4 + 0xfc) + 1;
        }
        if (iVar3 == 2) {
          if (iRam805fd0a0 != 0) {
            if (iRam805fd0bc == 0) {
code_r0x802dd128:
              if (iRam805fd0a0 != iRamf68000a4) {
                iRamf68000a4 = iRam805fd0a0;
              }
            }
            else {
              iRam805fd0bc = iRam805fd0bc + 1;
              if (6 < iRam805fd0bc) {
                iRam805fd0bc = 0;
                goto code_r0x802dd128;
              }
              if (iRam805fd0bc == 0) goto code_r0x802dd128;
            }
            if (iRam805fd0a8 != 0) {
              if (*(int *)(&UNK_805e6188 + iVar1 * 0x78) < 4) {
                uRamf6300054 = uRamf6300054 & 0xfffff7ff;
                uRamf68002b0 = uRamf68002b0 & 0xffffffbf;
                uRamf6800004 = uRamf6800004 | 0x200;
              }
              else {
                uRamf6300054 = uRamf6300054 | 0x800;
                uRamf68002b0 = uRamf68002b0 | 0x40;
                uRamf6800004 = uRamf6800004 & 0xfffffdff;
              }
              uRamf6800098 = uRamf6800098 | 0x4000000;
              iRam805fd0a8 = 0;
              iRam805fd0bc = 1;
            }
          }
        }
        else if ((iVar3 == 1) && (iRam805fd0a4 != 0)) {
          if (iRam805fd0a4 != iRamf6800094) {
            iRamf6800094 = iRam805fd0a4;
          }
          iRam805fd0a4 = 0;
        }
        if ((*(uint *)(iVar3 * 0x51c + param_2 + 0x84) & 8) != 0) {
          disableIRQinterrupts();
          iVar4 = param_2 + iVar3 * 0x51c;
          *(uint *)(iVar4 + 0x84) = *(uint *)(iVar4 + 0x84) & 0xfffffff7;
          __wake_up(param_2 + iVar3 * 0x51c + 0x94,1,1,0);
        }
      }
      else {
        disableIRQinterrupts();
        iVar4 = param_2 + iVar3 * 0x51c;
        piVar9 = *(int **)(iVar4 + 0x124);
        if (piVar9 != (int *)(iVar4 + 0x124)) {
          if (*(int *)(iVar4 + 0x8c) != 0) {
            if (iVar3 < 3) {
              ark_disp_set_osd_format
                        (iVar3,2,*(undefined4 *)(iVar4 + 0x1ac),*(undefined4 *)(iVar4 + 0x1b0));
              ark_disp_set_osd_source_size
                        (iVar3,*(undefined4 *)(iVar4 + 0x168),*(undefined4 *)(iVar4 + 0x16c));
              ark_disp_set_osd_layer_size
                        (iVar3,*(undefined4 *)(iVar4 + 0x168),*(undefined4 *)(iVar4 + 0x16c));
              ark_disp_set_osd_layer_position
                        (iVar3,*(undefined4 *)(iVar4 + 0x170),*(undefined4 *)(iVar4 + 0x174));
            }
            else {
              iVar2 = iVar3 + -3;
              if (iVar2 == 0) {
                iVar4 = iVar3 * 0x51c + param_2;
                ark_disp_set_video_format
                          (0,2,*(undefined4 *)(iVar4 + 0x1ac),*(undefined4 *)(iVar4 + 0x1b0),1);
                ark_disp_set_video_source_size
                          (0,*(undefined4 *)(iVar4 + 0x168),*(undefined4 *)(iVar4 + 0x16c));
                ark_disp_set_video_win_size
                          (0,*(undefined4 *)(iVar4 + 0x168),*(undefined4 *)(iVar4 + 0x16c));
                ark_disp_set_video_layer_size
                          (0,*(undefined4 *)(iVar4 + 0x168),*(undefined4 *)(iVar4 + 0x16c));
                ark_disp_set_video_layer_position
                          (0,*(undefined4 *)(iVar4 + 0x170),*(undefined4 *)(iVar4 + 0x174));
              }
            }
            *(undefined4 *)(iVar3 * 0x51c + param_2 + 0x8c) = 0;
          }
          if (iVar2 < 3) {
            ark_disp_set_osd_data_addr(iVar2,piVar9[-3]);
          }
          else {
            iVar4 = iVar3 * 0x51c + param_2;
            ark_disp_set_video_data_addr
                      (iVar2 + -3,2,*(undefined4 *)(iVar4 + 0x168),*(undefined4 *)(iVar4 + 0x16c),
                       piVar9[-3],0,0);
          }
          piVar8 = (int *)piVar9[1];
          iVar4 = *piVar9;
          *(int **)(iVar4 + 4) = piVar8;
          *piVar8 = iVar4;
          *piVar9 = 0x100100;
          piVar9[1] = 0x200200;
          disableIRQinterrupts();
          puVar5 = *(undefined4 **)(param_2 + 0x1ad4);
          *(int **)(param_2 + 0x1ad4) = piVar9;
          *piVar9 = param_2 + 0x1ad0;
          piVar9[1] = (int)puVar5;
          *puVar5 = piVar9;
          enableIRQinterrupts();
          iVar4 = iVar3 * 0x51c + param_2;
          *(int *)(iVar4 + 300) = *(int *)(iVar4 + 300) + -1;
          if ((*(uint *)(iVar4 + 0x84) & 2) != 0) {
            disableIRQinterrupts();
            iVar4 = param_2 + iVar3 * 0x51c;
            *(uint *)(iVar4 + 0x84) = *(uint *)(iVar4 + 0x84) & 0xfffffffd;
            __wake_up(param_2 + iVar3 * 0x51c + 0x94,1,1,0);
          }
        }
      }
      iVar3 = iVar2 + 1;
    } while (iVar3 < 5);
  }
  return 1;
}


```

## Function: `ark_disp_scal_intr_handler` (@ 802dd2cc)

```c

undefined4 ark_disp_scal_intr_handler(undefined4 param_1,int param_2)

{
  uRamf6800180 = uRamf6800180 & 0xfffffeff;
  hrtimer_start(param_2 + 0x50,param_2,1500000,0,1);
  return 1;
}


```

## Function: `ark_disp_wait_lcd_frame_int` (@ 802dd314)

```c

void ark_disp_wait_lcd_frame_int(void)

{
  do {
  } while ((uRamf6800180 & 1) == 0);
  return;
}


```

## Function: `ark_disp_wait_tvenc_frame_int` (@ 802dd32c)

```c

void ark_disp_wait_tvenc_frame_int(void)

{
  do {
  } while ((uRamf6800180 & 8) == 0);
  return;
}


```

## Function: `ark_disp_enable_interrupts` (@ 802dd344)

```c

/* WARNING: Restarted to delay deadcode elimination for space: ram */

void ark_disp_enable_interrupts(void)

{
  int iVar1;
  int iVar2;
  int iVar3;
  uint uVar4;
  
  iVar1 = iRam805fd094;
  iVar3 = iRam805fd094 * 0x78;
  uRamf680017c = 0;
  uVar4 = *(uint *)(&UNK_805e61c0 + iVar3);
  if ((uVar4 & 0x1f) == 0) {
    if (uVar4 != 0x1f && uVar4 != 0) goto code_r0x802dd3c4;
  }
  else {
    iVar2 = is_interlace_tvenc(&UNK_805e6184 + iVar3);
    if (iVar2 == 0) {
      uRamf680017c = uRamf680017c | 8;
    }
    else {
      uRamf680017c = uRamf680017c | 0x80;
    }
    if (*(int *)(&UNK_805e61c0 + iVar1 * 0x78) != 0x1f &&
        *(int *)(&UNK_805e61c0 + iVar1 * 0x78) != 0) {
code_r0x802dd3c4:
      uRamf680017c = uRamf680017c | 8;
      iVar3 = is_interlace_tvout(&UNK_805e6184 + iVar3);
      if (iVar3 != 0) {
        uRamf680017c = uRamf680017c | 0x80;
      }
    }
    if ((*(uint *)(&UNK_805e61c0 + iVar1 * 0x78) & 0x1f) == 0x1f) goto code_r0x802dd42c;
  }
  uRamf680017c = uRamf680017c | 1;
code_r0x802dd42c:
  uRamf680017c = uRamf680017c | 0x100;
  return;
}


```

## Function: `ark_disp_disable_interrupts` (@ 802dd454)

```c

void ark_disp_disable_interrupts(void)

{
  uRamf680017c = 0;
  return;
}


```

## Function: `ark_disp_wait_frame_sync_interrupt` (@ 802dd468)

```c

int ark_disp_wait_frame_sync_interrupt(void)

{
  int iVar1;
  undefined1 auStack_28 [4];
  undefined4 uStack_24;
  undefined4 uStack_20;
  code *pcStack_1c;
  undefined4 ***pppuStack_18;
  undefined4 ***pppuStack_14;
  
  *(undefined4 *)(iRam805fd0ac + 0x1c9c) = 0;
  iVar1 = msecs_to_jiffies(100);
  if (*(int *)(iRam805fd0ac + 0x1c9c) == 0) {
    uStack_20 = *(undefined4 *)(((uint)auStack_28 & 0xffffe000) + 0xc);
    pcStack_1c = autoremove_wake_function;
    pppuStack_18 = &pppuStack_18;
    uStack_24 = 0;
    pppuStack_14 = pppuStack_18;
    do {
      prepare_to_wait(iRam805fd0ac + 0x1c94,&uStack_24,1);
      if (*(int *)(iRam805fd0ac + 0x1c9c) != 0) break;
      if ((**(uint **)(*(int *)(((uint)auStack_28 & 0xffffe000) + 0xc) + 4) & 1) != 0) {
        iVar1 = -0x200;
        break;
      }
      iVar1 = schedule_timeout(iVar1);
    } while (iVar1 != 0);
    finish_wait(iRam805fd0ac + 0x1c94,&uStack_24);
  }
  if (-1 < iVar1) {
    if (iVar1 == 0) {
      iVar1 = -0x6e;
    }
    else {
      iVar1 = 0;
    }
  }
  return iVar1;
}


```

## Function: `ark_disp_wait_tvout_frame_sync_interrupt` (@ 802dd584)

```c

int ark_disp_wait_tvout_frame_sync_interrupt(void)

{
  int iVar1;
  undefined1 auStack_28 [4];
  undefined4 uStack_24;
  undefined4 uStack_20;
  code *pcStack_1c;
  undefined4 ***pppuStack_18;
  undefined4 ***pppuStack_14;
  
  *(undefined4 *)(iRam805fd0ac + 0x1ca0) = 0;
  iVar1 = msecs_to_jiffies(100);
  if (*(int *)(iRam805fd0ac + 0x1ca0) == 0) {
    uStack_20 = *(undefined4 *)(((uint)auStack_28 & 0xffffe000) + 0xc);
    pcStack_1c = autoremove_wake_function;
    pppuStack_18 = &pppuStack_18;
    uStack_24 = 0;
    pppuStack_14 = pppuStack_18;
    do {
      prepare_to_wait(iRam805fd0ac + 0x1c94,&uStack_24,1);
      if (*(int *)(iRam805fd0ac + 0x1ca0) != 0) break;
      if ((**(uint **)(*(int *)(((uint)auStack_28 & 0xffffe000) + 0xc) + 4) & 1) != 0) {
        iVar1 = -0x200;
        break;
      }
      iVar1 = schedule_timeout(iVar1);
    } while (iVar1 != 0);
    finish_wait(iRam805fd0ac + 0x1c94,&uStack_24);
  }
  if (-1 < iVar1) {
    if (iVar1 == 0) {
      iVar1 = -0x6e;
    }
    else {
      iVar1 = 0;
    }
  }
  return iVar1;
}


```

## Function: `ark_disp_set_gui_tvout` (@ 802dd6a0)

```c

undefined4 ark_disp_set_gui_tvout(int param_1)

{
  int iVar1;
  int iVar2;
  int iVar3;
  undefined1 auStack_68 [8];
  undefined4 uStack_60;
  undefined4 uStack_5c;
  undefined4 uStack_58;
  undefined4 uStack_54;
  undefined4 uStack_50;
  undefined4 uStack_44;
  undefined4 uStack_3c;
  undefined4 uStack_38;
  undefined4 uStack_34;
  int iStack_2c;
  int iStack_28;
  undefined4 uStack_24;
  undefined4 uStack_20;
  undefined4 uStack_1c;
  
  iStack_2c = 0;
  iStack_28 = 0;
  uStack_24 = 0;
  uStack_20 = 0;
  uStack_1c = 0;
  memset(auStack_68,0,0x3c);
  iVar1 = iRam805fd0ac;
  iVar2 = iRam805fd094;
  iVar3 = *(int *)(&UNK_805e61c4 + iRam805fd094 * 0x78);
  if ((*(int *)(&UNK_805e6188 + iRam805fd094 * 0x78) < 4) && (*(int *)(iRam805fd0ac + 0x1c50) == 0))
  {
    *(int *)(iRam805fd0ac + 0x1c4c) = param_1;
    if (param_1 == 0) {
      ark_disp_set_video_en_tvenc(0,0);
    }
    else {
      uStack_24 = 0x10;
      uStack_20 = 0x80;
      uStack_1c = 0x80;
      iStack_2c = param_1;
      iStack_28 = iVar3;
      ark_disp_set_tvenc_cfg(&iStack_2c);
      uStack_60 = *(undefined4 *)(&UNK_805e6190 + iVar2 * 0x78);
      uStack_5c = *(undefined4 *)(&UNK_805e6194 + iVar2 * 0x78);
      if (iVar3 == 0xc) {
        uStack_44 = 0x14;
        uStack_3c = 0x2b2;
        uStack_38 = 0x1e0;
      }
      else if (iVar3 == 0xb) {
        uStack_44 = 0x14;
        uStack_3c = 0x2b2;
        uStack_38 = 0x240;
      }
      else {
        uStack_3c = 0x2d0;
        uStack_38 = 0x1e0;
      }
      iVar2 = iVar1 + 0xf9c;
      uStack_50 = 7;
      uStack_34 = 1;
      *(undefined4 *)(iVar1 + 0xfa4) = 0;
      uStack_58 = uStack_60;
      uStack_54 = uStack_5c;
      ark_disp_set_video_en_tvenc(0,0);
      ark_disp_wait_tvout_frame_sync_interrupt(iVar2);
      ark_fb_update_window(iVar2,auStack_68);
      ark_disp_set_video_data_addr(0,0,0,0,uRamf6800080,0,0);
      ark_disp_set_video_en_tvenc(0,1);
    }
  }
  return 0;
}


```

## Function: `ark_disp_dev_init` (@ 802dd858)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined4
ark_disp_dev_init(undefined4 *param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  undefined1 uVar1;
  int iVar2;
  undefined4 uVar3;
  undefined4 uVar4;
  undefined4 extraout_r3;
  undefined4 uVar5;
  undefined4 *puVar6;
  int iVar7;
  undefined4 *puVar8;
  undefined4 *puVar9;
  int iVar10;
  int iVar11;
  uint uVar12;
  undefined4 *puVar13;
  uint uVar14;
  
  iVar11 = iRam805fd094;
  if (uRam805eeed4 == 0) {
    iVar10 = iRam805fd094 * 0x78;
    param_1[0x711] = *(undefined4 *)(&UNK_805e6190 + iVar10);
    uVar5 = *(undefined4 *)(&UNK_805e6194 + iVar10);
    param_1[0x712] = uVar5;
  }
  else {
    iVar10 = iRam805fd094 * 0x78;
    param_1[0x711] = *(undefined4 *)(&UNK_805e61f0 + iVar10);
    param_1[0x712] = *(undefined4 *)(&UNK_805e61f4 + iVar10);
    printk(&UNK_80530044);
    uVar5 = extraout_r3;
  }
  if (param_1 == (undefined4 *)0x0) {
    return 0xfffffff2;
  }
  puRam805fd0ac = param_1;
  __init_waitqueue_head(param_1 + 2,&UNK_80530068,0x805fd0c0,uVar5,param_4);
  __init_waitqueue_head(param_1 + 0x725,&UNK_80530078,0x805fd0c0);
  hrtimer_init(param_1 + 6,1,1);
  param_1[0xe] = scal_timer_handler;
  iVar10 = 0;
  uRam805fd0b0 = 0;
  uRam805fd0b8 = 0;
  uRam805fd0b4 = 0;
  uRam805fd098 = 0;
  uRam805fd09c = 0;
  *param_1 = 0xffffffff;
  param_1[1] = 0xffffffff;
  param_1[0x6a0] = param_1 + 0x6a0;
  param_1[0x6a1] = param_1 + 0x6a0;
  param_1[0x6a2] = 0;
  param_1[0x6a3] = 0;
  *(undefined1 *)(param_1 + 0x68d) = 0;
  *(undefined1 *)(param_1 + 0x675) = 1;
  param_1[0x676] = 0;
  *(undefined1 *)(param_1 + 0x677) = 0x10;
  *(undefined1 *)((int)param_1 + 0x19dd) = 0x80;
  *(undefined1 *)((int)param_1 + 0x19de) = 0x80;
  *(undefined1 *)(param_1 + 0x678) = 1;
  param_1[0x679] = 0xffffffff;
  *(undefined1 *)(param_1 + 0x67a) = 0x10;
  *(undefined1 *)((int)param_1 + 0x19e9) = 0x80;
  *(undefined1 *)((int)param_1 + 0x19ea) = 0x80;
  puVar13 = param_1 + 0x6a6;
  param_1[0x6a6] = puVar13;
  param_1[0x6a7] = puVar13;
  param_1[0x6a8] = 0;
  puVar8 = param_1 + 0x6b5;
  puVar9 = param_1 + 0x6b7;
  do {
    iVar2 = param_1[0x712] * param_1[0x711] * 2;
    puVar9[-2] = iVar2;
    iVar2 = __get_free_pages(0xd0,0x20 - LZCOUNT(iVar2 - 1U >> 0xc));
    puVar9[-4] = iVar2;
    if (iVar2 == 0) {
      printk(&UNK_80530090,_UNK_802ddf0c);
      iVar11 = iVar10 + -1;
      if (iVar10 < 0) {
        return 0xfffffff4;
      }
      puVar9 = param_1 + iVar10 * 0x10 + 0x6a3;
      do {
        free_pages(*puVar9,0x20 - LZCOUNT(puVar9[2] - 1 >> 0xc));
        iVar11 = iVar11 + -1;
        puVar9 = puVar9 + -0x10;
      } while (iVar11 != -2);
      return 0xfffffff4;
    }
    puVar9[-3] = iVar2 + -0x7f000000;
    puVar8[2] = puVar9;
    puVar9[1] = puVar9;
    puVar6 = (undefined4 *)param_1[0x6a7];
    param_1[0x6a7] = puVar9;
    puVar8[2] = puVar13;
    puVar9[1] = puVar6;
    *puVar6 = puVar9;
    param_1[0x6a8] = param_1[0x6a8] + 1;
    iVar10 = iVar10 + 1;
    puVar8 = puVar8 + 0x10;
    puVar9 = puVar9 + 0x10;
  } while (iVar10 != 4);
  param_1[0x6e9] = param_1 + 0x6e9;
  param_1[0x6ea] = param_1 + 0x6e9;
  uVar12 = 0;
  param_1[0x6eb] = 0;
  *(undefined1 *)(param_1 + 0x6a4) = 1;
  *(undefined1 *)((int)param_1 + 0x1a91) = 1;
  *(undefined1 *)((int)param_1 + 0x1a92) = 0;
  uVar5 = _UNK_802ddf10;
  iVar11 = iVar11 * 0x78;
  puVar9 = param_1;
  do {
    puVar9[0x12] = uVar12;
    puVar9[0x14] = 0;
    __init_waitqueue_head(puVar9 + 0x17,&UNK_805300a8,uVar5);
    puVar9[0x13] = 0;
    puVar9[0x19] = 2;
    puVar9[0x1a] = 2;
    iVar2 = param_1[0x711];
    iVar7 = param_1[0x712];
    iVar10 = iVar7 * iVar2 * 4;
    puVar9[0x1b] = iVar10;
    puVar9[0x1c] = iVar10;
    puVar9[0x1d] = iVar7 * iVar2 * 8;
    puVar9[0x30] = 0;
    puVar9[0x31] = 0;
    puVar8 = puVar9;
    do {
      puVar8[0x20] = 0;
      puVar8[0x21] = 0;
      puVar8[0x22] = 0;
      puVar8 = puVar8 + 4;
    } while (puVar8 != puVar9 + 0x10);
    if (uVar12 == 0) {
      if (1 < uRam805eeed4) goto code_r0x802ddbcc;
code_r0x802ddbb4:
      puVar9[0x1e] = 0xcb400000;
      puVar9[0x1f] = 0xb400000;
    }
    else {
      if (uVar12 == 3) {
        if (1 < uRam805eeed4) goto code_r0x802ddbb4;
code_r0x802ddbcc:
        uVar3 = __get_free_pages(0xd0,0);
        puVar9[0x1e] = uVar3;
      }
      else {
        if (uVar12 != 2) goto code_r0x802ddbcc;
        uVar3 = __get_free_pages(0xd0,0x20 - LZCOUNT(param_1[0x2ab] - 1 >> 0xc));
        param_1[0x2ac] = uVar3;
      }
      if (puVar9[0x1e] == 0) {
        printk(&UNK_805300c8,_UNK_802ddf0c);
        iVar11 = uVar12 - 1;
        if ((int)uVar12 < 0) {
          return 0xfffffff4;
        }
        param_1 = param_1 + uVar12 * 0x147;
        do {
          free_pages(param_1[-0x129],0x20 - LZCOUNT(param_1[-0x12a] - 1 >> 0xc));
          iVar11 = iVar11 + -1;
          param_1 = param_1 + -0x147;
        } while (iVar11 != -2);
        return 0xfffffff4;
      }
      puVar9[0x1f] = puVar9[0x1e] + -0x7f000000;
    }
    puVar9[0x43] = puVar9[0x1e];
    puVar9[0x44] = puVar9[0x1f];
    puVar9[0x32] = puVar9 + 0x32;
    puVar9[0x33] = puVar9 + 0x32;
    puVar9[0x35] = puVar9 + 0x35;
    puVar9[0x36] = puVar9 + 0x35;
    puVar9[0x38] = puVar9 + 0x38;
    puVar9[0x39] = puVar9 + 0x38;
    puVar9[0x3b] = puVar9 + 0x3b;
    puVar9[0x3c] = puVar9 + 0x3b;
    puVar9[0x34] = 0;
    puVar9[0x3a] = 0;
    puVar9[0x3d] = 0;
    if ((uVar12 == 4) && (iRam805eec8c == 0)) {
      *(undefined1 *)(param_1 + 0x562) = 1;
    }
    else {
      *(undefined1 *)(puVar9 + 0x46) = 0;
    }
    *(undefined1 *)((int)puVar9 + 0x119) = 0;
    *(undefined1 *)((int)puVar9 + 0x11a) = 1;
    if ((uint)puVar9[0x12] < 3) {
      *(undefined1 *)((int)puVar9 + 0x11b) = 1;
    }
    else {
      *(undefined1 *)((int)puVar9 + 0x11b) = 0;
    }
    puVar9[0x47] = (uint)((uint)puVar9[0x12] >= 3);
    puVar9[0x48] = (uint)((*(uint *)(&UNK_805e61c0 + iVar11) >> (uVar12 & 0xff) & 1) != 0);
    puVar9[0x49] = 8;
    if ((uint)puVar9[0x12] < 3) {
      uVar3 = param_1[0x711];
      puVar9[0x4a] = uVar3;
      uVar4 = param_1[0x712];
      puVar9[0x4b] = uVar4;
      puVar9[0x4c] = uVar3;
      puVar9[0x4d] = uVar4;
      puVar9[0x4e] = 0;
      puVar9[0x4f] = 0;
      puVar9[0x50] = uVar3;
      puVar9[0x51] = uVar4;
      puVar9[0x52] = 0;
      puVar9[0x53] = 0;
    }
    else {
      uVar3 = param_1[0x711];
      puVar9[0x4a] = uVar3;
      uVar4 = param_1[0x712];
      puVar9[0x4b] = uVar4;
      if (uRam805eeed4 == 0) {
        puVar9[0x4c] = uVar3;
        puVar9[0x4d] = uVar4;
      }
      else {
        puVar9[0x4c] = *(undefined4 *)(&UNK_805e6190 + iVar11);
        puVar9[0x4d] = *(undefined4 *)(&UNK_805e6194 + iVar11);
      }
      puVar9[0x4e] = 0;
      puVar9[0x4f] = 0;
      puVar9[0x50] = param_1[0x711];
      puVar9[0x51] = param_1[0x712];
      puVar9[0x52] = 0;
      puVar9[0x53] = 0;
    }
    puVar9[0x60] = 0x20;
    puVar9[0x54] = (puVar9[0x4a] & 0x7ffffff) << 2;
    *(undefined1 *)(puVar9 + 0x55) = 1;
    *(undefined1 *)((int)puVar9 + 0x155) = 0xff;
    uVar14 = puVar9[0x12];
    if (uVar14 < 3) {
      uVar1 = ark_disp_get_osd_hue(uVar14);
      *(undefined1 *)((int)puVar9 + 0x156) = uVar1;
      uVar1 = ark_disp_get_osd_saturation(uVar14);
      *(undefined1 *)((int)puVar9 + 0x157) = uVar1;
      uVar1 = ark_disp_get_osd_brightness(uVar14);
      *(undefined1 *)(puVar9 + 0x56) = uVar1;
      uVar1 = ark_disp_get_osd_contrast(uVar14);
      *(undefined1 *)((int)puVar9 + 0x159) = uVar1;
    }
    else {
      iVar10 = uVar14 - 3;
      uVar1 = ark_disp_get_video_hue(iVar10);
      *(undefined1 *)((int)puVar9 + 0x156) = uVar1;
      uVar1 = ark_disp_get_video_saturation(iVar10);
      *(undefined1 *)((int)puVar9 + 0x157) = uVar1;
      uVar1 = ark_disp_get_video_brightness(iVar10);
      *(undefined1 *)(puVar9 + 0x56) = uVar1;
      uVar1 = ark_disp_get_video_contrast(iVar10);
      *(undefined1 *)((int)puVar9 + 0x159) = uVar1;
    }
    *(undefined1 *)((int)puVar9 + 0x15a) = 0;
    *(undefined1 *)((int)puVar9 + 0x15b) = 0;
    *(undefined1 *)(puVar9 + 0x57) = 0;
    *(undefined1 *)((int)puVar9 + 0x15d) = 0;
    *(undefined1 *)((int)puVar9 + 0x15e) = 0;
    *(undefined1 *)((int)puVar9 + 0x15f) = 0;
    *(undefined1 *)(puVar9 + 0x58) = 0;
    puVar9[0x59] = 0;
    puVar9[0x5a] = 0;
    puVar9[0x5b] = 0;
    puVar9[0x5c] = 0;
    uVar12 = uVar12 + 1;
    puVar9 = puVar9 + 0x147;
    if (uVar12 == 5) {
      ark_disp_set_lcd_backcolor(0x10,0x80,0x80);
      return 0;
    }
  } while( true );
}


```

## Function: `ark_disp_set_osd_format_2` (@ 802ddf14)

```c

void ark_disp_set_osd_format_2(int param_1,int param_2)

{
  if (param_1 == 0) {
    uRamf6800074 = uRamf6800074 & 0xffff0fff | param_2 << 0xc;
    return;
  }
  if (param_1 == 1) {
    uRamf6800088 = uRamf6800088 & 0xffff0fff | param_2 << 0xc;
    return;
  }
  if (param_1 != 2) {
    return;
  }
  uRamf6800098 = uRamf6800098 & 0xffff0fff | param_2 << 0xc;
  return;
}


```

## Function: `ark_disp_set_osd_format` (@ 802ddf98)

```c

void ark_disp_set_osd_format(int param_1,int param_2,int param_3,int param_4)

{
  uint uVar1;
  
  uVar1 = (uint)(param_2 - 2U < 2);
  ark_disp_set_osd_format_2();
  if (param_1 == 0) {
    uRamf6800074 = uRamf6800074 & 0xff80ffff | 0x20000 | param_3 << 0x12 | param_4 << 0x15 |
                   uVar1 << 0x10;
    return;
  }
  if (param_1 != 1) {
    if (param_1 == 2) {
      uRamf6800098 = uRamf6800098 & 0xff80ffff | 0x20000 | param_3 << 0x12 | param_4 << 0x15 |
                     uVar1 << 0x10;
      return;
    }
    return;
  }
  uRamf6800088 = uRamf6800088 & 0xff80ffff | 0x20000 | param_3 << 0x12 | param_4 << 0x15 |
                 uVar1 << 0x10;
  return;
}


```

## Function: `ark_disp_set_osd_source_size` (@ 802de064)

```c

void ark_disp_set_osd_source_size(int param_1,uint param_2,int param_3)

{
  if (param_1 == 1) {
    uRamf6800174 = param_2 | param_3 << 0xc;
    return;
  }
  if (param_1 == 2) {
    uRamf6800178 = param_2 | param_3 << 0xc;
    return;
  }
  if (param_1 == 0) {
    uRamf6800170 = param_2 | param_3 << 0xc;
  }
  return;
}


```

## Function: `ark_disp_set_osd_layer_size` (@ 802de0b4)

```c

void ark_disp_set_osd_layer_size(int param_1,uint param_2,int param_3)

{
  if (param_1 == 1) {
    uRamf680008c = param_2 | param_3 << 0xc;
    return;
  }
  if (param_1 == 2) {
    uRamf680009c = param_2 | param_3 << 0xc;
    return;
  }
  if (param_1 == 0) {
    uRamf6800078 = param_2 | param_3 << 0xc;
  }
  return;
}


```

## Function: `ark_disp_set_osd_layer_position` (@ 802de104)

```c

void ark_disp_set_osd_layer_position(int param_1,uint param_2,int param_3)

{
  uint uVar1;
  uint uVar2;
  bool bVar3;
  
  bVar3 = (int)param_2 < 0;
  if (bVar3) {
    param_2 = -param_2;
  }
  uVar1 = (uint)bVar3;
  bVar3 = param_3 < 0;
  if (bVar3) {
    param_3 = -param_3;
  }
  uVar2 = (uint)bVar3;
  if (param_1 == 1) {
    uRamf6800090 = param_2 | uVar1 << 0xc | uVar2 << 0x19 | param_3 << 0xd;
    return;
  }
  if (param_1 == 2) {
    uRamf68000a0 = param_2 | uVar1 << 0xc | uVar2 << 0x19 | param_3 << 0xd;
    return;
  }
  if (param_1 != 0) {
    return;
  }
  uRamf680007c = param_2 | uVar1 << 0xc | uVar2 << 0x19 | param_3 << 0xd;
  return;
}


```

## Function: `ark_disp_set_osd_win_point` (@ 802de190)

```c

void ark_disp_set_osd_win_point(int param_1,uint param_2,int param_3)

{
  if (param_1 == 1) {
    uRamf6800164 = param_2 | param_3 << 0xc;
    return;
  }
  if (param_1 == 2) {
    uRamf6800168 = param_2 | param_3 << 0xc;
    return;
  }
  if (param_1 == 0) {
    uRamf6800160 = param_2 | param_3 << 0xc;
  }
  return;
}


```

## Function: `ark_disp_set_osd_priority_lcd` (@ 802de1e0)

```c

void ark_disp_set_osd_priority_lcd(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0x10;
  }
  else if (param_1 == 2) {
    iVar1 = 0x18;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 8;
  }
  uRamf6800060 = uRamf6800060 & ~(7 << iVar1) | param_2 << iVar1;
  return;
}


```

## Function: `ark_disp_set_osd_priority_tvenc` (@ 802de238)

```c

void ark_disp_set_osd_priority_tvenc(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0x10;
  }
  else if (param_1 == 2) {
    iVar1 = 0x18;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 8;
  }
  uRamf6800068 = uRamf6800068 & ~(7 << iVar1) | param_2 << iVar1;
  return;
}


```

## Function: `ark_disp_set_osd_clk_sel` (@ 802de290)

```c

void ark_disp_set_osd_clk_sel(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0xc;
  }
  else if (param_1 == 2) {
    iVar1 = 0xb;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xd;
  }
  if (param_2 == 0) {
    uRamf6300054 = uRamf6300054 & ~(1 << iVar1);
  }
  else {
    uRamf6300054 = uRamf6300054 | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_get_osd_en_lcd` (@ 802de2ec)

```c

uint ark_disp_get_osd_en_lcd(int param_1)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 8;
  }
  else if (param_1 == 2) {
    iVar1 = 9;
  }
  else {
    iVar1 = 7;
  }
  return uRamf6800004 >> iVar1 & 1;
}


```

## Function: `ark_disp_set_osd_en_lcd` (@ 802de320)

```c

void ark_disp_set_osd_en_lcd(int param_1,int param_2)

{
  if (param_1 == 1) {
    if (param_2 != 0) {
      uRamf6300054 = uRamf6300054 & 0xffffefff;
      uRamf68002b0 = uRamf68002b0 & 0xffffffdf;
      uRamf6800004 = uRamf6800004 | 0x100;
      return;
    }
    uRamf6800004 = uRamf6800004 & 0xfffffeff;
    return;
  }
  if (param_1 == 2) {
    if (param_2 != 0) {
      uRamf6300054 = uRamf6300054 & 0xfffff7ff;
      uRamf68002b0 = uRamf68002b0 & 0xffffffbf;
      uRamf6800004 = uRamf6800004 | 0x200;
      return;
    }
    uRamf6800004 = uRamf6800004 & 0xfffffdff;
    return;
  }
  if (param_1 != 0) {
    return;
  }
  if (param_2 != 0) {
    uRamf6300054 = uRamf6300054 & 0xffffdfff;
    uRamf68002b0 = uRamf68002b0 & 0xffffffef;
    uRamf6800004 = uRamf6800004 | 0x80;
    return;
  }
  uRamf6800004 = uRamf6800004 & 0xffffff7f;
  return;
}


```

## Function: `ark_disp_get_osd_en_tvenc` (@ 802de440)

```c

uint ark_disp_get_osd_en_tvenc(int param_1)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 5;
  }
  else if (param_1 == 2) {
    iVar1 = 6;
  }
  else {
    iVar1 = 4;
  }
  return uRamf68002b0 >> iVar1 & 1;
}


```

## Function: `ark_disp_set_osd_en_tvenc` (@ 802de474)

```c

void ark_disp_set_osd_en_tvenc(int param_1,int param_2)

{
  if (param_1 == 1) {
    if (param_2 != 0) {
      uRamf6300054 = uRamf6300054 | 0x1000;
      uRamf68002b0 = uRamf68002b0 | 0x20;
      uRamf6800004 = uRamf6800004 & 0xfffffeff;
      return;
    }
    uRamf68002b0 = uRamf68002b0 & 0xffffffdf;
    return;
  }
  if (param_1 == 2) {
    if (param_2 != 0) {
      uRamf6300054 = uRamf6300054 | 0x800;
      uRamf68002b0 = uRamf68002b0 | 0x40;
      uRamf6800004 = uRamf6800004 & 0xfffffdff;
      return;
    }
    uRamf68002b0 = uRamf68002b0 & 0xffffffbf;
    return;
  }
  if (param_1 != 0) {
    return;
  }
  if (param_2 != 0) {
    uRamf6300054 = uRamf6300054 | 0x2000;
    uRamf68002b0 = uRamf68002b0 | 0x10;
    uRamf6800004 = uRamf6800004 & 0xffffff7f;
    return;
  }
  uRamf68002b0 = uRamf68002b0 & 0xffffffef;
  return;
}


```

## Function: `ark_disp_set_osd_alpha` (@ 802de594)

```c

void ark_disp_set_osd_alpha(int param_1,uint param_2)

{
  if (param_1 == 1) {
    uRamf6800088 = param_2 | uRamf6800088 & 0xffffff00;
    return;
  }
  if (param_1 != 2) {
    if (param_1 != 0) {
      return;
    }
    uRamf6800074 = param_2 | uRamf6800074 & 0xffffff00;
    return;
  }
  uRamf6800098 = param_2 | uRamf6800098 & 0xffffff00;
  return;
}


```

## Function: `ark_disp_get_osd_hue` (@ 802de618)

```c

uint ark_disp_get_osd_hue(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf680014c;
  if ((param_1 != 1) && (uVar1 = uRamf6800154, param_1 != 2)) {
    uVar1 = uRamf6800144;
  }
  return uVar1 >> 0x18;
}


```

## Function: `ark_disp_get_osd_saturation` (@ 802de674)

```c

uint ark_disp_get_osd_saturation(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf680014c;
  if ((param_1 != 1) && (uVar1 = uRamf6800154, param_1 != 2)) {
    uVar1 = uRamf6800144;
  }
  return (uVar1 & 0xffffff) >> 0x10;
}


```

## Function: `ark_disp_get_osd_brightness` (@ 802de6d0)

```c

uint ark_disp_get_osd_brightness(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf680014c;
  if ((param_1 != 1) && (uVar1 = uRamf6800154, param_1 != 2)) {
    uVar1 = uRamf6800144;
  }
  return (uVar1 & 0xffff) >> 8;
}


```

## Function: `ark_disp_get_osd_contrast` (@ 802de72c)

```c

uint ark_disp_get_osd_contrast(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf680014c;
  if ((param_1 != 1) && (uVar1 = uRamf6800154, param_1 != 2)) {
    uVar1 = uRamf6800144;
  }
  return uVar1 & 0xff;
}


```

## Function: `ark_disp_set_osd_hue` (@ 802de788)

```c

void ark_disp_set_osd_hue(int param_1,int param_2)

{
  if (param_1 == 1) {
    uRamf680014c = uRamf680014c & 0xffffff | param_2 << 0x18;
    return;
  }
  if (param_1 != 2) {
    if (param_1 != 0) {
      return;
    }
    uRamf6800144 = uRamf6800144 & 0xffffff | param_2 << 0x18;
    return;
  }
  uRamf6800154 = uRamf6800154 & 0xffffff | param_2 << 0x18;
  return;
}


```

## Function: `ark_disp_set_osd_saturation` (@ 802de80c)

```c

void ark_disp_set_osd_saturation(int param_1,int param_2)

{
  if (param_1 == 1) {
    uRamf680014c = uRamf680014c & 0xff00ffff | param_2 << 0x10;
    return;
  }
  if (param_1 != 2) {
    if (param_1 != 0) {
      return;
    }
    uRamf6800144 = uRamf6800144 & 0xff00ffff | param_2 << 0x10;
    return;
  }
  uRamf6800154 = uRamf6800154 & 0xff00ffff | param_2 << 0x10;
  return;
}


```

## Function: `ark_disp_set_osd_brightness` (@ 802de890)

```c

void ark_disp_set_osd_brightness(int param_1,int param_2)

{
  if (param_1 == 1) {
    uRamf680014c = uRamf680014c & 0xffff00ff | param_2 << 8;
    return;
  }
  if (param_1 != 2) {
    if (param_1 != 0) {
      return;
    }
    uRamf6800144 = uRamf6800144 & 0xffff00ff | param_2 << 8;
    return;
  }
  uRamf6800154 = uRamf6800154 & 0xffff00ff | param_2 << 8;
  return;
}


```

## Function: `ark_disp_set_osd_contrast` (@ 802de914)

```c

void ark_disp_set_osd_contrast(int param_1,uint param_2)

{
  if (param_1 == 1) {
    uRamf680014c = param_2 | uRamf680014c & 0xffffff00;
    return;
  }
  if (param_1 != 2) {
    if (param_1 != 0) {
      return;
    }
    uRamf6800144 = param_2 | uRamf6800144 & 0xffffff00;
    return;
  }
  uRamf6800154 = param_2 | uRamf6800154 & 0xffffff00;
  return;
}


```

## Function: `ark_disp_set_osd_alpha_blend_en_lcd` (@ 802de998)

```c

void ark_disp_set_osd_alpha_blend_en_lcd(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0xf;
  }
  else if (param_1 == 2) {
    iVar1 = 0x11;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xd;
  }
  if (param_2 == 0) {
    uRamf6800064 = uRamf6800064 & ~(1 << iVar1);
  }
  else {
    uRamf6800064 = uRamf6800064 | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_osd_alpha_blend_en_tvenc` (@ 802de9f4)

```c

void ark_disp_set_osd_alpha_blend_en_tvenc(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0xf;
  }
  else if (param_1 == 2) {
    iVar1 = 0x11;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xd;
  }
  if (param_2 == 0) {
    uRamf680006c = uRamf680006c & ~(1 << iVar1);
  }
  else {
    uRamf680006c = uRamf680006c | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_osd_per_pix_alpha_blend_en_lcd` (@ 802dea50)

```c

void ark_disp_set_osd_per_pix_alpha_blend_en_lcd(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0xe;
  }
  else if (param_1 == 2) {
    iVar1 = 0x10;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xc;
  }
  if (param_2 == 0) {
    uRamf6800064 = uRamf6800064 & ~(1 << iVar1);
  }
  else {
    uRamf6800064 = uRamf6800064 | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_osd_per_pix_alpha_blend_en_tvenc` (@ 802deaac)

```c

void ark_disp_set_osd_per_pix_alpha_blend_en_tvenc(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0xe;
  }
  else if (param_1 == 2) {
    iVar1 = 0x10;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xc;
  }
  if (param_2 == 0) {
    uRamf680006c = uRamf680006c & ~(1 << iVar1);
  }
  else {
    uRamf680006c = uRamf680006c | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_osd_blend_mode_lcd` (@ 802deb08)

```c

void ark_disp_set_osd_blend_mode_lcd(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0x14;
  }
  else if (param_1 == 2) {
    iVar1 = 0x1c;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xc;
  }
  uRamf6800060 = uRamf6800060 & ~(0xf << iVar1) | param_2 << iVar1;
  return;
}


```

## Function: `ark_disp_set_osd_blend_mode_tvenc` (@ 802deb60)

```c

void ark_disp_set_osd_blend_mode_tvenc(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 0x14;
  }
  else if (param_1 == 2) {
    iVar1 = 0x1c;
  }
  else {
    if (param_1 != 0) {
      return;
    }
    iVar1 = 0xc;
  }
  uRamf6800068 = uRamf6800068 & ~(0xf << iVar1) | param_2 << iVar1;
  return;
}


```

## Function: `ark_disp_set_osd_colorkey` (@ 802debb8)

```c

void ark_disp_set_osd_colorkey(int param_1,int param_2,int param_3,int param_4,uint param_5)

{
  if (param_1 == 1) {
    uRamf68000f0 = param_5 | param_4 << 8 | param_3 << 0x10 | param_2 << 0x18;
    return;
  }
  if (param_1 != 2) {
    if (param_1 != 0) {
      return;
    }
    uRamf68000ec = param_5 | param_4 << 8 | param_3 << 0x10 | param_2 << 0x18;
    return;
  }
  uRamf68000f4 = param_5 | param_4 << 8 | param_3 << 0x10 | param_2 << 0x18;
  return;
}


```

## Function: `ark_disp_get_osd_colorkey` (@ 802dec30)

```c

void ark_disp_get_osd_colorkey(int param_1,undefined4 *param_2)

{
  if (param_1 == 1) {
    *param_2 = uRamf68000f0;
    return;
  }
  if (param_1 == 2) {
    *param_2 = uRamf68000f4;
    return;
  }
  if (param_1 == 0) {
    *param_2 = uRamf68000ec;
  }
  return;
}


```

## Function: `ark_disp_set_osd_colorkey_thld` (@ 802dec80)

```c

void ark_disp_set_osd_colorkey_thld(int param_1,int param_2,int param_3,uint param_4)

{
  if (param_1 == 1) {
    uRamf68000e0 = param_4 | param_3 << 8 | param_2 << 0x10;
    return;
  }
  if (param_1 == 2) {
    uRamf68000e4 = param_4 | param_3 << 8 | param_2 << 0x10;
    return;
  }
  if (param_1 == 0) {
    uRamf68000dc = param_4 | param_3 << 8 | param_2 << 0x10;
  }
  return;
}


```

## Function: `ark_disp_get_osd_colorkey_thld` (@ 802decdc)

```c

void ark_disp_get_osd_colorkey_thld(int param_1,undefined4 *param_2)

{
  if (param_1 == 1) {
    *param_2 = uRamf68000e0;
    return;
  }
  if (param_1 == 2) {
    *param_2 = uRamf68000e4;
    return;
  }
  if (param_1 == 0) {
    *param_2 = uRamf68000dc;
  }
  return;
}


```

## Function: `ark_disp_set_osd_layer_cut` (@ 802ded2c)

```c

void ark_disp_set_osd_layer_cut(int param_1,uint param_2,int param_3,uint param_4,int param_5)

{
  if (param_1 == 0) {
    uRamf6800104 = param_2 & 0xfff | param_3 << 0xc;
    uRamf6800108 = param_4 & 0xfff | param_5 << 0xc;
    return;
  }
  if (param_1 == 1) {
    uRamf680010c = param_2 & 0xfff | param_3 << 0xc;
    uRamf6800110 = param_4 & 0xfff | param_5 << 0xc;
    return;
  }
  if (param_1 != 2) {
    return;
  }
  uRamf6800114 = param_2 & 0xfff | param_3 << 0xc;
  uRamf6800118 = param_4 & 0xfff | param_5 << 0xc;
  return;
}


```

## Function: `ark_disp_palette_config` (@ 802dedbc)

```c

void ark_disp_palette_config(int param_1,undefined4 *param_2)

{
  undefined4 *puVar1;
  undefined4 *puVar2;
  
  if (param_1 == 0) {
    return;
  }
  puVar1 = param_2;
  do {
    puVar2 = puVar1 + 1;
    *(undefined4 *)((-0x97ffc00 - (int)param_2) + (int)puVar1) = *puVar1;
    puVar1 = puVar2;
  } while (puVar2 != param_2 + param_1);
  return;
}


```

## Function: `ark_disp_set_osd_palette` (@ 802dedf0)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void ark_disp_set_osd_palette
               (undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  uRamf6800098 = uRamf6800098 | 0x200;
  switch(param_1) {
  case 0:
    ark_disp_palette_config(2,&PALETTE_2_320240,uRamf6800098,0xf6800000,param_4);
    uRamf6800074 = uRamf6800074 & 0xfffff3ff;
    uRamf6800088 = uRamf6800088 & 0xfffff3ff;
    uRamf6800098 = uRamf6800098 & 0xfffff3ff;
    break;
  case 1:
    ark_disp_palette_config(4,_UNK_802def74,uRamf6800098,0xf6800000,param_4);
    uRamf6800074 = uRamf6800074 & 0xfffff3ff | 0x400;
    uRamf6800088 = uRamf6800088 & 0xfffff3ff | 0x400;
    uRamf6800098 = uRamf6800098 & 0xfffff3ff | 0x400;
    break;
  case 2:
    ark_disp_palette_config(0x10,_UNK_802def78,uRamf6800098,0xf6800000,param_4);
    uRamf6800074 = uRamf6800074 & 0xfffff3ff | 0x800;
    uRamf6800088 = uRamf6800088 & 0xfffff3ff | 0x800;
    uRamf6800098 = uRamf6800098 & 0xfffff3ff | 0x800;
    break;
  case 3:
    ark_disp_palette_config(0x100,_UNK_802def7c,uRamf6800098,0xf6800000,param_4);
    uRamf6800074 = uRamf6800074 | 0xc00;
    uRamf6800088 = uRamf6800088 | 0xc00;
    uRamf6800098 = uRamf6800098 | 0xc00;
  }
  uRamf6800098 = uRamf6800098 & 0xfffffdff;
  return;
}


```

## Function: `ark_disp_set_osd_data_addr` (@ 802def80)

```c

void ark_disp_set_osd_data_addr(int param_1,undefined4 param_2)

{
  if (param_1 == 0) {
    uRamf6800080 = param_2;
    return;
  }
  if (param_1 != 1) {
    if (param_1 == 2) {
      uRamf68000a4 = param_2;
    }
    return;
  }
  uRamf6800094 = param_2;
  return;
}


```

## Function: `ark_disp_get_osd_data_addr` (@ 802defc0)

```c

int ark_disp_get_osd_data_addr(int param_1)

{
  if (param_1 == 0) {
    return iRamf6800080;
  }
  if (param_1 == 1) {
    return iRamf6800094;
  }
  if (param_1 == 2) {
    return iRamf68000a4;
  }
  return param_1;
}


```

## Function: `ark_disp_set_osd_data_addr_cvbs` (@ 802df00c)

```c

void ark_disp_set_osd_data_addr_cvbs
               (int param_1,undefined4 param_2,int param_3,undefined4 param_4,int param_5)

{
  if (param_1 == 0) {
    iRamf6800080 = param_5;
    switch(param_2) {
    case 2:
    case 4:
    case 5:
      iRamf68002f0 = param_5 + param_3 * 2;
      return;
    case 3:
    case 6:
    case 7:
      iRamf68002f0 = param_5 + param_3 * 4;
      return;
    }
  }
  else if (param_1 == 1) {
    iRamf6800094 = param_5;
    switch(param_2) {
    case 2:
    case 4:
    case 5:
      iRamf68002f4 = param_5 + param_3 * 2;
      return;
    case 3:
    case 6:
    case 7:
      iRamf68002f4 = param_5 + param_3 * 4;
      return;
    }
  }
  else {
    if (param_1 != 2) {
      return;
    }
    iRamf68000a4 = param_5;
    switch(param_2) {
    case 2:
    case 4:
    case 5:
      iRamf68002f8 = param_5 + param_3 * 2;
      return;
    case 3:
    case 6:
    case 7:
      iRamf68002f8 = param_5 + param_3 * 4;
    }
  }
  return;
}


```

## Function: `ark_disp_set_osd_double_buffer_en` (@ 802df13c)

```c

void ark_disp_set_osd_double_buffer_en(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf6800074 = uRamf6800074 & 0xfeffffff;
    }
    else {
      uRamf6800074 = uRamf6800074 | 0x1000000;
    }
    return;
  }
  if (param_1 != 1) {
    if (param_1 == 2) {
      if (param_2 == 0) {
        uRamf6800098 = uRamf6800098 & 0xfeffffff;
      }
      else {
        uRamf6800098 = uRamf6800098 | 0x1000000;
      }
      return;
    }
    return;
  }
  if (param_2 == 0) {
    uRamf6800088 = uRamf6800088 & 0xfeffffff;
  }
  else {
    uRamf6800088 = uRamf6800088 | 0x1000000;
  }
  return;
}


```

## Function: `ark_disp_set_osd_frame_mode` (@ 802df1b4)

```c

void ark_disp_set_osd_frame_mode(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf6800074 = uRamf6800074 & 0xfbffffff;
    }
    else {
      uRamf6800074 = uRamf6800074 | 0x4000000;
    }
    return;
  }
  if (param_1 != 1) {
    if (param_1 == 2) {
      if (param_2 == 0) {
        uRamf6800098 = uRamf6800098 & 0xfbffffff;
      }
      else {
        uRamf6800098 = uRamf6800098 | 0x4000000;
      }
      return;
    }
    return;
  }
  if (param_2 == 0) {
    uRamf6800088 = uRamf6800088 & 0xfbffffff;
  }
  else {
    uRamf6800088 = uRamf6800088 | 0x4000000;
  }
  return;
}


```

## Function: `ark_disp_set_osd_frame_invert` (@ 802df22c)

```c

void ark_disp_set_osd_frame_invert(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf6800074 = uRamf6800074 & 0xfdffffff;
    }
    else {
      uRamf6800074 = uRamf6800074 | 0x2000000;
    }
    return;
  }
  if (param_1 != 1) {
    if (param_1 == 2) {
      if (param_2 == 0) {
        uRamf6800098 = uRamf6800098 & 0xfdffffff;
      }
      else {
        uRamf6800098 = uRamf6800098 | 0x2000000;
      }
      return;
    }
    return;
  }
  if (param_2 == 0) {
    uRamf6800088 = uRamf6800088 & 0xfdffffff;
  }
  else {
    uRamf6800088 = uRamf6800088 | 0x2000000;
  }
  return;
}


```

## Function: `ark_disp_set_video_format_2` (@ 802df2a4)

```c

void ark_disp_set_video_format_2(int param_1,uint param_2)

{
  if (param_1 == 0) {
    uRamf680003c = param_2 | uRamf680003c & 0xfffffff0;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800320 = param_2 | uRamf6800320 & 0xfffffff0;
  return;
}


```

## Function: `ark_disp_set_video_format` (@ 802df2fc)

```c

/* WARNING: Restarted to delay deadcode elimination for space: ram */

void ark_disp_set_video_format(int param_1,uint param_2,int param_3,int param_4,int param_5)

{
  int iVar1;
  int iVar2;
  int iVar3;
  
  switch(param_2) {
  case 2:
    iVar2 = 0;
    iVar3 = 0;
    iVar1 = 0;
    break;
  default:
    iVar2 = 0;
    iVar3 = 1;
    iVar1 = 1;
    break;
  case 4:
  case 5:
  case 6:
  case 7:
  case 8:
  case 9:
  case 10:
  case 0xb:
  case 0xc:
    iVar2 = 0;
    iVar3 = 0;
    iVar1 = 1;
    break;
  case 0x10:
  case 0x11:
    iVar2 = 1;
    iVar3 = 1;
    iVar1 = 1;
  }
  param_2 = param_2 & 0xf;
  if (param_1 != 0) {
    if (param_1 == 1) {
      uRamf6800320 = param_5 << 9 | 0x400100U | param_3 << 0xe | param_4 << 0x11 | param_2 |
                     iVar2 << 0x15 | iVar1 << 5 | iVar3 << 4;
      if (param_2 == 1) {
        uRamf6800320 = uRamf6800320 | 0x2000;
      }
      return;
    }
    return;
  }
  uRamf680003c = param_5 << 9 | 0x400100U | param_3 << 0xe | param_4 << 0x11 | param_2 |
                 iVar2 << 0x15 | iVar1 << 5 | iVar3 << 4;
  if (param_2 == 1) {
    uRamf680003c = uRamf680003c | 0x800;
  }
  return;
}


```

## Function: `ark_disp_set_video_scal` (@ 802df440)

```c

/* WARNING: Restarted to delay deadcode elimination for space: ram */

void ark_disp_set_video_scal
               (int param_1,uint param_2,int param_3,int param_4,int param_5,int param_6,
               uint param_7,int param_8,int param_9,int param_10)

{
  uint uVar1;
  
  if (param_9 == 0 || param_8 == 0) {
    return;
  }
  if (param_1 == 0) {
    uRamf68000b0 = 0xa0;
    if ((uint)((param_4 + param_5 + param_8) * 3) >> 1 < param_2) {
      uRamf68000b0 = 0xe0;
    }
    uRamf68000bc = param_7 | param_5 << 8;
    uRamf68000b4 = __udivsi3(param_2 << 10);
    uRamf68000b4 = uRamf68000b4 | param_4 << 0x12;
    uVar1 = __udivsi3(param_3 << 10,param_6 + param_7 + param_9);
    uRamf68000b8 = uVar1 | param_6 << 0x12;
    if ((uVar1 & 0x3ffff) == 0x400) {
      uRamf68000b0 = uRamf68000b0 | 0x1001;
    }
    if (param_10 != 0) {
      if ((uVar1 & 0x3ffff) == 0x400) {
        uRamf68000b8 = uRamf68000b8 - 1;
      }
      uRamf68000b0 = uRamf68000b0 & 0xfffff1ff | 0xa00;
      uRamf68002b0 = uRamf68002b0 & 0xfffffeff;
      return;
    }
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800354 = 0xa0;
  if ((uint)((param_4 + param_5 + param_8) * 3) >> 1 < param_2) {
    uRamf6800354 = 0xe0;
  }
  uRamf6800360 = param_7 | param_5 << 8;
  uRamf6800358 = __udivsi3(param_2 << 10);
  uRamf6800358 = uRamf6800358 | param_4 << 0x12;
  uVar1 = __udivsi3(param_3 << 10,param_6 + param_7 + param_9);
  uRamf680035c = uVar1 | param_6 << 0x12;
  if ((uVar1 & 0x3ffff) == 0x400) {
    uRamf6800354 = uRamf6800354 | 0x1001;
  }
  if (iRam805eeed4 == 2) {
    if (uRam805eee9c != 0) {
      uRamf6800358 = uRam805eee9c;
    }
    if (uRam805eeea0 != 0) {
      uRamf680035c = uRam805eeea0;
    }
  }
  if (param_10 != 0) {
    if ((uRamf680035c & 0x3ffff) == 0x400) {
      uRamf680035c = uRamf680035c - 1;
    }
    uRamf6800354 = uRamf6800354 & 0xfffff1ff | 0xa00;
    uRamf68002b0 = uRamf68002b0 & 0xfffffeff;
    return;
  }
  return;
}


```

## Function: `ark_disp_set_video2_writeback_en` (@ 802df6b4)

```c

void ark_disp_set_video2_writeback_en(int param_1,int param_2,int param_3,undefined4 param_4)

{
  if (param_1 != 0) {
    uRamf6800004 = uRamf6800004 | 0x400;
    uRamf6800384 = param_4;
    iRamf6800388 = param_3 * param_2;
    uRamf680032c = uRamf680032c & 0xfff | (((uRamf680032c & 0xffffff) >> 0xc) + 100) * 0x1000;
    uRamf6800320 = uRamf6800320 & 0xfefffeff | 0x6000000;
    return;
  }
  uRamf6800320 = uRamf6800320 & 0xfeffffff;
  uRamf6800004 = uRamf6800004 & 0xfffffbff | 0x40;
  uRamf6800130 = uRamf6800130 | 0x400;
  return;
}


```

## Function: `ark_disp_set_video_source_size` (@ 802df770)

```c

void ark_disp_set_video_source_size(int param_1,uint param_2,int param_3)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      uRamf6800324 = param_2 | param_3 << 0xc;
    }
    return;
  }
  uRamf680016c = param_2 | param_3 << 0xc;
  return;
}


```

## Function: `ark_disp_set_video_layer_size` (@ 802df7a4)

```c

void ark_disp_set_video_layer_size(int param_1,uint param_2,int param_3)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      uRamf6800330 = param_2 | param_3 << 0xc;
    }
    return;
  }
  uRamf6800044 = param_2 | param_3 << 0xc;
  return;
}


```

## Function: `ark_disp_set_video_layer_position` (@ 802df7d8)

```c

void ark_disp_set_video_layer_position(int param_1,uint param_2,int param_3)

{
  uint uVar1;
  uint uVar2;
  bool bVar3;
  
  bVar3 = (int)param_2 < 0;
  if (bVar3) {
    param_2 = -param_2;
  }
  uVar1 = (uint)bVar3;
  bVar3 = param_3 < 0;
  if (bVar3) {
    param_3 = -param_3;
  }
  uVar2 = (uint)bVar3;
  if (param_1 == 0) {
    uRamf680004c = param_2 | uVar1 << 0xc | uVar2 << 0x19 | param_3 << 0xd;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800334 = param_2 | uVar1 << 0xc | uVar2 << 0x19 | param_3 << 0xd;
  return;
}


```

## Function: `ark_disp_set_video_win_size` (@ 802df840)

```c

void ark_disp_set_video_win_size(int param_1,uint param_2,int param_3)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      uRamf680032c = param_2 | param_3 << 0xc;
    }
    return;
  }
  uRamf6800040 = param_2 | param_3 << 0xc;
  return;
}


```

## Function: `ark_disp_set_video_win_point` (@ 802df874)

```c

void ark_disp_set_video_win_point(int param_1,uint param_2,int param_3)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      uRamf6800328 = param_2 | param_3 << 0xc;
    }
    return;
  }
  uRamf680015c = param_2 | param_3 << 0xc;
  return;
}


```

## Function: `ark_disp_set_video_alpha` (@ 802df8a8)

```c

void ark_disp_set_video_alpha(int param_1,uint param_2)

{
  if (param_1 == 0) {
    uRamf6800048 = param_2 | uRamf6800048 & 0xffffff00;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800048 = uRamf6800048 & 0xffff00ff | param_2 << 8;
  return;
}


```

## Function: `ark_disp_set_video_alpha_blend_en_lcd` (@ 802df900)

```c

void ark_disp_set_video_alpha_blend_en_lcd(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 0) {
    iVar1 = 0xb;
  }
  else {
    if (param_1 != 1) {
      return;
    }
    iVar1 = 9;
  }
  if (param_2 == 0) {
    uRamf6800064 = uRamf6800064 & ~(1 << iVar1);
  }
  else {
    uRamf6800064 = uRamf6800064 | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_video_alpha_blend_en_tvenc` (@ 802df948)

```c

void ark_disp_set_video_alpha_blend_en_tvenc(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 0) {
    iVar1 = 0xb;
  }
  else {
    if (param_1 != 1) {
      return;
    }
    iVar1 = 9;
  }
  if (param_2 == 0) {
    uRamf680006c = uRamf680006c & ~(1 << iVar1);
  }
  else {
    uRamf680006c = uRamf680006c | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_video_per_pix_alpha_blend_en_lcd` (@ 802df990)

```c

void ark_disp_set_video_per_pix_alpha_blend_en_lcd(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 0) {
    iVar1 = 10;
  }
  else {
    if (param_1 != 1) {
      return;
    }
    iVar1 = 8;
  }
  if (param_2 == 0) {
    uRamf6800064 = uRamf6800064 & ~(1 << iVar1);
  }
  else {
    uRamf6800064 = uRamf6800064 | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_video_per_pix_alpha_blend_en_tvenc` (@ 802df9d8)

```c

void ark_disp_set_video_per_pix_alpha_blend_en_tvenc(int param_1,int param_2)

{
  int iVar1;
  
  if (param_1 == 0) {
    iVar1 = 10;
  }
  else {
    if (param_1 != 1) {
      return;
    }
    iVar1 = 8;
  }
  if (param_2 == 0) {
    uRamf680006c = uRamf680006c & ~(1 << iVar1);
  }
  else {
    uRamf680006c = uRamf680006c | 1 << iVar1;
  }
  return;
}


```

## Function: `ark_disp_set_video_blend_mode_lcd` (@ 802dfa20)

```c

void ark_disp_set_video_blend_mode_lcd(int param_1,int param_2)

{
  if (param_1 == 0) {
    uRamf6800060 = uRamf6800060 & 0xffffff0f | param_2 << 4;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800064 = uRamf6800064 & 0xffffff0f | param_2 << 4;
  return;
}


```

## Function: `ark_disp_set_video_blend_mode_tvenc` (@ 802dfa78)

```c

void ark_disp_set_video_blend_mode_tvenc(int param_1,int param_2)

{
  if (param_1 == 0) {
    uRamf6800068 = uRamf6800068 & 0xffffff0f | param_2 << 4;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf680006c = uRamf680006c & 0xffffff0f | param_2 << 4;
  return;
}


```

## Function: `ark_disp_set_video_colorkey` (@ 802dfad0)

```c

void ark_disp_set_video_colorkey(int param_1,int param_2,int param_3,int param_4,uint param_5)

{
  if (param_1 == 0) {
    uRamf68000e8 = param_5 | param_4 << 8 | param_3 << 0x10 | param_2 << 0x18;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800378 = param_5 | param_4 << 8 | param_3 << 0x10 | param_2 << 0x18;
  return;
}


```

## Function: `ark_disp_get_video_colorkey` (@ 802dfb20)

```c

void ark_disp_get_video_colorkey(int param_1,undefined4 *param_2)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      *param_2 = uRamf6800378;
    }
    return;
  }
  *param_2 = uRamf68000e8;
  return;
}


```

## Function: `ark_disp_set_video_colorkey_thld` (@ 802dfb54)

```c

void ark_disp_set_video_colorkey_thld(int param_1,int param_2,int param_3,uint param_4)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      uRamf6800374 = param_4 | param_3 << 8 | param_2 << 0x10;
    }
    return;
  }
  uRamf68000d8 = param_4 | param_3 << 8 | param_2 << 0x10;
  return;
}


```

## Function: `ark_disp_get_video_colorkey_thld` (@ 802dfb90)

```c

void ark_disp_get_video_colorkey_thld(int param_1,undefined4 *param_2)

{
  if (param_1 != 0) {
    if (param_1 == 1) {
      *param_2 = uRamf6800374;
    }
    return;
  }
  *param_2 = uRamf68000d8;
  return;
}


```

## Function: `ark_disp_set_video_priority_lcd` (@ 802dfbc4)

```c

void ark_disp_set_video_priority_lcd(int param_1,uint param_2)

{
  if (param_1 == 0) {
    uRamf6800060 = param_2 | uRamf6800060 & 0xfffffff0;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf6800064 = param_2 | uRamf6800064 & 0xfffffff0;
  return;
}


```

## Function: `ark_disp_set_video_priority_tvenc` (@ 802dfc1c)

```c

void ark_disp_set_video_priority_tvenc(int param_1,uint param_2)

{
  if (param_1 == 0) {
    uRamf6800068 = param_2 | uRamf6800068 & 0xfffffff0;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf680006c = param_2 | uRamf680006c & 0xfffffff0;
  return;
}


```

## Function: `ark_disp_set_video_clk_sel` (@ 802dfc74)

```c

void ark_disp_set_video_clk_sel(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf6300054 = uRamf6300054 & 0xffffbfff;
    }
    else {
      uRamf6300054 = uRamf6300054 | 0x4000;
    }
    return;
  }
  if (param_1 == 1) {
    if (param_2 == 0) {
      uRamf6300060 = uRamf6300060 & 0xefffffff;
    }
    else {
      uRamf6300060 = uRamf6300060 | 0x10000000;
    }
    return;
  }
  return;
}


```

## Function: `ark_disp_get_video_en_lcd` (@ 802dfcc8)

```c

uint ark_disp_get_video_en_lcd(int param_1)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 6;
  }
  else {
    iVar1 = 5;
  }
  return uRamf6800004 >> iVar1 & 1;
}


```

## Function: `ark_disp_set_video_en_lcd` (@ 802dfcec)

```c

void ark_disp_set_video_en_lcd(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 != 0) {
      uRamf6300054 = uRamf6300054 & 0xffffbfff;
      uRamf68002b0 = uRamf68002b0 & 0xfffffffb;
      uRamf6800004 = uRamf6800004 | 0x20;
      return;
    }
    uRamf6800004 = uRamf6800004 & 0xffffffdf;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  if (param_2 != 0) {
    uRamf6300060 = uRamf6300060 & 0xefffffff;
    uRamf68002b0 = uRamf68002b0 & 0xfffffff7;
    uRamf6800004 = uRamf6800004 | 0x40;
    uRamf6800130 = uRamf6800130 & 0xfffff0ff;
    return;
  }
  uRamf6800004 = uRamf6800004 & 0xffffffbf;
  return;
}


```

## Function: `ark_disp_get_video_en_tvenc` (@ 802dfdbc)

```c

uint ark_disp_get_video_en_tvenc(int param_1)

{
  int iVar1;
  
  if (param_1 == 1) {
    iVar1 = 3;
  }
  else {
    iVar1 = 2;
  }
  return uRamf68002b0 >> iVar1 & 1;
}


```

## Function: `ark_disp_set_video_en_tvenc` (@ 802dfde0)

```c

void ark_disp_set_video_en_tvenc(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 != 0) {
      uRamf6300054 = uRamf6300054 | 0x4000;
      uRamf68002b0 = uRamf68002b0 | 4;
      uRamf6800004 = uRamf6800004 & 0xffffffdf;
      return;
    }
    uRamf68002b0 = uRamf68002b0 & 0xfffffffb;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  if (param_2 != 0) {
    uRamf6300060 = uRamf6300060 | 0x10000000;
    uRamf68002b0 = uRamf68002b0 | 8;
    uRamf6800004 = uRamf6800004 & 0xffffffbf;
    uRamf6800130 = uRamf6800130 & 0xfffff0ff;
    return;
  }
  uRamf68002b0 = uRamf68002b0 & 0xfffffff7;
  return;
}


```

## Function: `ark_disp_get_video_hue` (@ 802dfeb0)

```c

uint ark_disp_get_video_hue(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf68001d8;
  if ((param_1 != 0) && (uVar1 = uRamf6800134, param_1 != 1)) {
    uVar1 = uRamf68001d8;
  }
  return uVar1 >> 0x18;
}


```

## Function: `ark_disp_get_video_saturation` (@ 802dfef8)

```c

uint ark_disp_get_video_saturation(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf68001d8;
  if ((param_1 != 0) && (uVar1 = uRamf6800134, param_1 != 1)) {
    uVar1 = uRamf68001d8;
  }
  return (uVar1 & 0xffffff) >> 0x10;
}


```

## Function: `ark_disp_get_video_brightness` (@ 802dff40)

```c

uint ark_disp_get_video_brightness(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf68001d8;
  if ((param_1 != 0) && (uVar1 = uRamf6800134, param_1 != 1)) {
    uVar1 = uRamf68001d8;
  }
  return (uVar1 & 0xffff) >> 8;
}


```

## Function: `ark_disp_get_video_contrast` (@ 802dff88)

```c

uint ark_disp_get_video_contrast(int param_1)

{
  uint uVar1;
  
  uVar1 = uRamf68001d8;
  if ((param_1 != 0) && (uVar1 = uRamf6800134, param_1 != 1)) {
    uVar1 = uRamf68001d8;
  }
  return uVar1 & 0xff;
}


```

## Function: `ark_disp_set_video_hue` (@ 802dffd0)

```c

void ark_disp_set_video_hue(int param_1,int param_2)

{
  if (param_1 == 0) {
    uRamf68001d8 = uRamf68001d8 & 0xffffff | param_2 << 0x18;
    return;
  }
  if (param_1 != 1) {
    uRamf68001d8 = uRamf68001d8 & 0xffffff | param_2 << 0x18;
    return;
  }
  uRamf6800134 = uRamf6800134 & 0xffffff | param_2 << 0x18;
  return;
}


```

## Function: `ark_disp_set_video_saturation` (@ 802e0050)

```c

void ark_disp_set_video_saturation(int param_1,int param_2)

{
  if (param_1 == 0) {
    uRamf68001d8 = uRamf68001d8 & 0xff00ffff | param_2 << 0x10;
    return;
  }
  if (param_1 != 1) {
    uRamf68001d8 = uRamf68001d8 & 0xff00ffff | param_2 << 0x10;
    return;
  }
  uRamf6800134 = uRamf6800134 & 0xff00ffff | param_2 << 0x10;
  return;
}


```

## Function: `ark_disp_set_video_brightness` (@ 802e00d0)

```c

void ark_disp_set_video_brightness(int param_1,int param_2)

{
  if (param_1 == 0) {
    uRamf68001d8 = uRamf68001d8 & 0xffff00ff | param_2 << 8;
    return;
  }
  if (param_1 != 1) {
    uRamf68001d8 = uRamf68001d8 & 0xffff00ff | param_2 << 8;
    return;
  }
  uRamf6800134 = uRamf6800134 & 0xffff00ff | param_2 << 8;
  return;
}


```

## Function: `ark_disp_set_video_contrast` (@ 802e0150)

```c

void ark_disp_set_video_contrast(int param_1,uint param_2)

{
  if (param_1 == 0) {
    uRamf68001d8 = param_2 | uRamf68001d8 & 0xffffff00;
    return;
  }
  if (param_1 != 1) {
    uRamf68001d8 = param_2 | uRamf68001d8 & 0xffffff00;
    return;
  }
  uRamf6800134 = param_2 | uRamf6800134 & 0xffffff00;
  return;
}


```

## Function: `ark_disp_set_video_layer_cut` (@ 802e01d0)

```c

void ark_disp_set_video_layer_cut(int param_1,uint param_2,int param_3,uint param_4,int param_5)

{
  if (param_1 == 0) {
    uRamf68000fc = param_2 & 0xfff | param_3 << 0xc;
    uRamf6800100 = param_4 & 0xfff | param_5 << 0xc;
    return;
  }
  if (param_1 != 1) {
    return;
  }
  uRamf680037c = param_2 & 0xfff | param_3 << 0xc;
  uRamf6800380 = param_4 & 0xfff | param_5 << 0xc;
  return;
}


```

## Function: `ark_disp_set_video_data_addr` (@ 802e0230)

```c

void ark_disp_set_video_data_addr
               (int param_1,int param_2,int param_3,int param_4,int param_5,int param_6,int param_7)

{
  uint uVar1;
  code *UNRECOVERED_JUMPTABLE;
  
  if (param_1 == 0) {
    iRamf6800054 = param_5;
    if (param_6 == 0) {
      iRamf6800058 = param_4 * param_3 + param_5;
    }
    else {
      iRamf6800058 = param_6;
    }
    if (param_7 == 0) {
      if (param_2 == 1) {
        uVar1 = (uint)(param_4 * param_3) >> 2;
      }
      else {
        uVar1 = (uint)(param_4 * param_3) >> 1;
      }
      iRamf680005c = iRamf6800058 + uVar1;
                    /* WARNING: Could not recover jumptable at 0x802e02ac. Too many branches */
                    /* WARNING: Treating indirect jump as call */
      (*UNRECOVERED_JUMPTABLE)();
      return;
    }
    iRamf680005c = param_7;
                    /* WARNING: Could not recover jumptable at 0x802e0288. Too many branches */
                    /* WARNING: Treating indirect jump as call */
    (*UNRECOVERED_JUMPTABLE)();
    return;
  }
                    /* WARNING: Could not recover jumptable at 0x802e02b4. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  if (param_1 != 1) {
    (*UNRECOVERED_JUMPTABLE)();
    return;
  }
  iRamf6800338 = param_5;
  if (param_6 == 0) {
    iRamf680033c = param_4 * param_3 + param_5;
  }
  else {
    iRamf680033c = param_6;
  }
  if (param_7 == 0) {
    if (param_2 == 1) {
      uVar1 = (uint)(param_4 * param_3) >> 2;
    }
    else {
      uVar1 = (uint)(param_4 * param_3) >> 1;
    }
    iRamf6800340 = iRamf680033c + uVar1;
                    /* WARNING: Could not recover jumptable at 0x802e0320. Too many branches */
                    /* WARNING: Treating indirect jump as call */
    (*UNRECOVERED_JUMPTABLE)();
    return;
  }
  iRamf6800340 = param_7;
                    /* WARNING: Could not recover jumptable at 0x802e02fc. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*UNRECOVERED_JUMPTABLE)();
  return;
}


```

## Function: `ark_disp_get_video_data_addr` (@ 802e0324)

```c

void ark_disp_get_video_data_addr
               (int param_1,undefined4 *param_2,undefined4 *param_3,undefined4 *param_4)

{
  if (param_1 == 0) {
    *param_2 = uRamf6800054;
    *param_3 = uRamf6800058;
    *param_4 = uRamf680005c;
    return;
  }
  *param_2 = uRamf6800338;
  *param_3 = uRamf680033c;
  *param_4 = uRamf6800340;
  return;
}


```

## Function: `ark_disp_set_video_data_addr_cvbs` (@ 802e0370)

```c

void ark_disp_set_video_data_addr_cvbs
               (int param_1,undefined4 param_2,uint param_3,int param_4,int param_5)

{
  if (param_1 == 0) {
    iRamf6800054 = param_5;
    switch(param_2) {
    case 0:
      iRamf6800058 = param_4 * param_3 + param_5;
      iRamf680005c = iRamf6800058 + (param_4 * param_3 >> 1);
      iRamf68002e4 = param_3 + param_5;
      iRamf68002e8 = (param_3 >> 1) + iRamf6800058;
      iRamf68002ec = (param_3 >> 1) + iRamf680005c;
      return;
    case 1:
      iRamf6800058 = param_4 * param_3 + param_5;
      iRamf680005c = iRamf6800058 + (param_4 * param_3 >> 2);
      iRamf68002e4 = param_3 + param_5;
      iRamf68002e8 = (param_3 >> 1) + iRamf6800058;
      iRamf68002ec = (param_3 >> 1) + iRamf680005c;
      return;
    case 2:
    case 4:
    case 5:
      iRamf68002e4 = param_5 + param_3 * 2;
      return;
    case 3:
    case 6:
    case 7:
      iRamf68002e4 = param_5 + param_3 * 4;
      return;
    }
  }
  else {
    if (param_1 != 1) {
      return;
    }
    iRamf6800338 = param_5;
    switch(param_2) {
    case 0:
      iRamf680033c = param_4 * param_3 + param_5;
      iRamf6800340 = iRamf680033c + (param_4 * param_3 >> 1);
      iRamf6800344 = param_3 + param_5;
      iRamf6800348 = (param_3 >> 1) + iRamf680033c;
      iRamf680034c = (param_3 >> 1) + iRamf6800340;
      return;
    case 1:
      iRamf680033c = param_4 * param_3 + param_5;
      iRamf6800340 = iRamf680033c + (param_4 * param_3 >> 2);
      iRamf6800344 = param_3 + param_5;
      iRamf6800348 = (param_3 >> 1) + iRamf680033c;
      iRamf680034c = (param_3 >> 1) + iRamf6800340;
      return;
    case 2:
    case 4:
    case 5:
      iRamf6800344 = param_5 + param_3 * 2;
      return;
    case 3:
    case 6:
    case 7:
      iRamf6800344 = param_5 + param_3 * 4;
    }
  }
  return;
}


```

## Function: `ark_disp_set_video_double_buffer_en` (@ 802e0598)

```c

void ark_disp_set_video_double_buffer_en(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf680003c = uRamf680003c & 0xffefffff;
    }
    else {
      uRamf680003c = uRamf680003c | 0x100000;
    }
    return;
  }
  if (param_1 == 1) {
    if (param_2 == 0) {
      uRamf6800320 = uRamf6800320 & 0xffefffff;
    }
    else {
      uRamf6800320 = uRamf6800320 | 0x100000;
    }
    return;
  }
  return;
}


```

## Function: `ark_disp_set_video_frame_mode` (@ 802e05e8)

```c

void ark_disp_set_video_frame_mode(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf680003c = uRamf680003c & 0xffffff7f;
    }
    else {
      uRamf680003c = uRamf680003c | 0x80;
    }
    return;
  }
  if (param_1 == 1) {
    if (param_2 == 0) {
      uRamf6800320 = uRamf6800320 & 0xffffff7f;
    }
    else {
      uRamf6800320 = uRamf6800320 | 0x80;
    }
    return;
  }
  return;
}


```

## Function: `ark_disp_set_video_frame_invert` (@ 802e0638)

```c

void ark_disp_set_video_frame_invert(int param_1,int param_2)

{
  if (param_1 == 0) {
    if (param_2 == 0) {
      uRamf680003c = uRamf680003c & 0xffffffbf;
    }
    else {
      uRamf680003c = uRamf680003c | 0x40;
    }
    return;
  }
  if (param_1 == 1) {
    if (param_2 == 0) {
      uRamf6800320 = uRamf6800320 & 0xffffffbf;
    }
    else {
      uRamf6800320 = uRamf6800320 | 0x40;
    }
    return;
  }
  return;
}


```

## Function: `ark_disp_select_pwm0_pad` (@ 802e0688)

```c

void ark_disp_select_pwm0_pad(void)

{
  undefined4 in_r3;
  
  uRamf63001e4 = uRamf63001e4 & 0xfffffffc | 2;
  printk(&UNK_805300e4,&__func___26173,100,uRamf63001e4,in_r3);
  return;
}


```

## Function: `ark_disp_select_pwm1_pad` (@ 802e06c0)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void ark_disp_select_pwm1_pad(void)

{
  undefined4 in_r3;
  
  uRamf63001e4 = uRamf63001e4 & 0xfffffff3 | 8;
  printk(&UNK_805300e4,_UNK_802e06f4,0x72,uRamf63001e4,in_r3);
  return;
}


```

## Function: `ark_disp_disable_led` (@ 802e06f8)

```c

void ark_disp_disable_led(void)

{
  return;
}


```

## Function: `ark_disp_enable_led` (@ 802e06fc)

```c

void ark_disp_enable_led(void)

{
  return;
}


```

## Function: `ark_disp_lcdl2rscanpadhigh` (@ 802e0700)

```c

void ark_disp_lcdl2rscanpadhigh(void)

{
  return;
}


```

## Function: `ark_disp_lcdl2rscanpadlow` (@ 802e0704)

```c

void ark_disp_lcdl2rscanpadlow(void)

{
  return;
}


```

## Function: `ark_disp_config_gamma` (@ 802e0708)

```c

void ark_disp_config_gamma(void)

{
  uRamf68001ec = 7;
  uRamf68001f0 = 0xf0a0604;
  uRamf68001f4 = 0x29221c15;
  uRamf68001f8 = 0x433c362f;
  uRamf68001fc = 0x5b565049;
  uRamf6800200 = 0x6f6b6661;
  uRamf6800204 = 0x7f7b7773;
  uRamf6800208 = 0x8d898682;
  uRamf680020c = 0x99969390;
  uRamf6800210 = 0xa4a19f9c;
  uRamf6800214 = 0xaeaba9a6;
  uRamf6800218 = 0xb9b6b4b1;
  uRamf680021c = 0xc4c1bebc;
  uRamf6800220 = 0xd0cdcac7;
  uRamf6800224 = 0xdfdbd7d4;
  uRamf6800228 = 0xefeae6e2;
  uRamf680022c = 0x401f9f4;
  uRamf6800230 = 0x150f0a06;
  uRamf6800234 = 0x2f29221c;
  uRamf6800238 = 0x49433c36;
  uRamf680023c = 0x615b5650;
  uRamf6800240 = 0x736f6b66;
  uRamf6800244 = 0x827f7b77;
  uRamf6800248 = 0x908d8986;
  uRamf680024c = 0x9c999693;
  uRamf6800250 = 0xa6a4a19f;
  uRamf6800254 = 0xb1aeaba9;
  uRamf6800258 = 0xbcb9b6b4;
  uRamf680025c = 0xc7c4c1be;
  uRamf6800260 = 0xd4d0cdca;
  uRamf6800264 = 0xe2dfdbd7;
  uRamf6800268 = 0xf4efeae6;
  uRamf680026c = 0x60401f9;
  uRamf6800270 = 0x1c150f0a;
  uRamf6800274 = 0x362f2922;
  uRamf6800278 = 0x5049433c;
  uRamf680027c = 0x66615b56;
  uRamf6800280 = 0x77736f6b;
  uRamf6800284 = 0x86827f7b;
  uRamf6800288 = 0x93908d89;
  uRamf680028c = 0x9f9c9996;
  uRamf6800290 = 0xa9a6a4a1;
  uRamf6800294 = 0xb4b1aeab;
  uRamf6800298 = 0xbebcb9b6;
  uRamf680029c = 0xcac7c4c1;
  uRamf68002a0 = 0xd7d4d0cd;
  uRamf68002a4 = 0xe6e2dfdb;
  uRamf68002a8 = 0xf9f4efea;
  return;
}


```

## Function: `ark_disp_config_D_tcon_800x480` (@ 802e0950)

```c

void ark_disp_config_D_tcon_800x480(void)

{
  uRamf6800188 = 0x6980089;
  uRamf680018c = 0x19005;
  uRamf6800190 = 0;
  uRamf6800194 = 0x1e014;
  uRamf6800198 = 0;
  uRamf680019c = 0;
  uRamf68001a0 = 0xe000;
  uRamf68001a4 = 0x1f01b;
  uRamf68001a8 = 0x1f01b;
  uRamf68001ac = 0x14010;
  uRamf68001b0 = 0;
  uRamf68001b4 = 0;
  uRamf68001b8 = 0x1010000;
  uRamf68001bc = 0x9080908;
  uRamf68001c0 = 8;
  uRamf68001c4 = 0x808080;
  uRamf68001c8 = 0x808080;
  uRamf68001cc = 0xffffff;
  uRamf68001d0 = 0xfff00000;
  return;
}


```

## Function: `ark_disp_config_lcd_clk` (@ 802e09fc)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void ark_disp_config_lcd_clk(void)

{
  uRamf6300050 = uRamf6300050 | 0x10;
  printk(&UNK_80530108,_UNK_802e0a3c,0x2a3,uRamf6300054);
  uRamf6300054 = 0xa0e80090;
  return;
}


```

## Function: `ark_disp_select_lcd_panel_pad` (@ 802e0a40)

```c

void ark_disp_select_lcd_panel_pad(void)

{
  uRamf63001c0 = 0x11111111;
  uRamf63001c4 = 0x11111111;
  uRamf63001c8 = 0x11111111;
  uRamf63001cc = 0x1111;
  return;
}


```

## Function: `ark_disp_set_lcd_panel_type` (@ 802e0a78)

```c

undefined4 ark_disp_set_lcd_panel_type(int param_1)

{
  uRamf6800004 = param_1 << 2 | 0x2800001;
  uRamf6800008 = 0x5210040;
  uRamf680000c = 0x122031f;
  uRamf6800010 = 0x77c28;
  uRamf680011c = 0x1a916d2a;
  uRamf6800120 = 0x1d12e060;
  uRamf6800124 = uRamf6800124 & 0xffffcc00 | 0x1029;
  uRamf68001d4 = 0x17;
  uRamf6800130 = 0x17;
  ark_disp_select_lcd_panel_pad();
  ark_disp_config_lcd_clk();
  ark_disp_select_pwm0_pad();
  ark_disp_select_pwm1_pad();
  return 0;
}


```

## Function: `ark_disp_set_lcd_en` (@ 802e0b0c)

```c

void ark_disp_set_lcd_en(undefined4 param_1)

{
  uRamf6800000 = param_1;
  return;
}


```

## Function: `ark_disp_set_lcd_backcolor` (@ 802e0b1c)

```c

void ark_disp_set_lcd_backcolor(int param_1,int param_2,uint param_3)

{
  uRamf6800050 = param_3 | param_2 << 8 | param_1 << 0x10;
  return;
}


```

## Function: `ark_disp_config_tvenc_ypbpr_timing` (@ 802e0b7c)

```c

void ark_disp_config_tvenc_ypbpr_timing(int param_1)

{
  int iVar1;
  uint uVar2;
  code *UNRECOVERED_JUMPTABLE;
  
  iVar1 = param_1 * 0x14;
  if ((&UNK_805e65cc)[iVar1] == '\x01') {
    uVar2 = *(uint *)(&UNK_805e65c0 + param_1 * 0x14) >> 1;
  }
  else if ((&UNK_805e65cc)[iVar1] == '\0') {
    uVar2 = *(uint *)(&UNK_805e65c0 + param_1 * 0x14);
  }
  else {
    uVar2 = *(uint *)(&UNK_805e65c0 + param_1 * 0x14);
  }
  iRamf68002b4 = (*(int *)(&UNK_805e65c4 + iVar1) + -1) * 0x100000;
  uRamf68002b8 = *(int *)(&UNK_805e65bc + iVar1) - 1U |
                 (*(int *)(&UNK_805e65c8 + iVar1) - 1U) * 0x2000;
  iRamf68002bc = (uVar2 - 1) * 0x400;
  uRamf68002c4 = *(int *)(&UNK_805e65c8 + iVar1) - 1U >> 1;
  uRamf68003ac = 0x27;
                    /* WARNING: Could not recover jumptable at 0x802e0c2c. Too many branches */
                    /* WARNING: Treating indirect jump as call */
  (*UNRECOVERED_JUMPTABLE)();
  return;
}


```

## Function: `ark_disp_enable_ypbpr_dac` (@ 802e0c30)

```c

void ark_disp_enable_ypbpr_dac(void)

{
  uRamf6300140 = uRamf6300140 | 0x180000;
  uRamf6300144 = uRamf6300144 | 0x20001;
  return;
}


```

## Function: `ark_disp_config_ypbpr_mode` (@ 802e0c58)

```c

void ark_disp_config_ypbpr_mode(uint param_1)

{
  uint uVar1;
  
  uRamf68002b0 = (uint)(byte)(&UNK_805e65cc)[param_1 * 0x14] << 8 | 1;
  uVar1 = param_1 * 4 | (uint)(byte)(&UNK_805e65cc)[param_1 * 0x14] << 6;
  if (param_1 < 4) {
    uVar1 = uVar1 | 0x83;
  }
  else {
    uVar1 = uVar1 | 3;
  }
  uRamf6800304 = uVar1 | 1;
  return;
}


```

## Function: `ark_disp_enable_tvenc_cvbs_dac` (@ 802e0ccc)

```c

void ark_disp_enable_tvenc_cvbs_dac(void)

{
  uRamf6300144 = uRamf6300144 | 0xc28000;
  return;
}


```

## Function: `ark_disp_tvenc_cvbsss_init_ntsc` (@ 802e0ce8)

```c

void ark_disp_tvenc_cvbsss_init_ntsc(void)

{
  uRamf6800800 = 0x21f07c1f;
  uRamf6800804 = 0x9002a;
  uRamf6800808 = 0x403b443f;
  uRamf680080c = 0xf20104;
  uRamf6800810 = 0x211700f0;
  uRamf6800814 = 0x241b001b;
  uRamf6800818 = 0x20d;
  uRamf680081c = 0x600f0f3e;
  uRamf6800820 = 0x89032005;
  uRamf6800824 = 0x2018904;
  uRamf6800828 = 0x50a00;
  uRamf680082c = 0x1003ff16;
  uRamf6800830 = 0x7ce;
  uRamf6800834 = 0x5a0;
  uRamf6800838 = 0x482714;
  uRamf680083c = 0x515c8a3;
  uRamf6800840 = 0x12815;
  uRamf6800844 = 0x702f7;
  uRamf6800848 = 0;
  uRamf680084c = 0;
  uRamf6800850 = 0x3ff0000;
  uRamf6800854 = 0xa0;
  return;
}


```

## Function: `ark_disp_tvenc_cvbs_init_pal` (@ 802e0ddc)

```c

void ark_disp_tvenc_cvbs_init_pal(void)

{
  uRamf6800800 = 0x2a098acb;
  uRamf6800804 = 0x9002a;
  uRamf6800808 = 0x20453e3f;
  uRamf680080c = 0xf20120;
  uRamf6800810 = 0x211700f0;
  uRamf6800814 = 0x241b001b;
  uRamf6800818 = 0x271;
  uRamf680081c = 0x600f0f3e;
  uRamf6800820 = 0x89032005;
  uRamf6800824 = 0x2018904;
  uRamf6800828 = 0x50a00;
  uRamf680082c = 0xc03ff16;
  uRamf6800830 = 0x7ce;
  uRamf6800834 = 0x5a0;
  uRamf6800838 = 0x48670e;
  uRamf680083c = 0x515c8a3;
  uRamf6800840 = 0x12815;
  uRamf6800844 = 0x702f7;
  uRamf6800848 = 0;
  uRamf680084c = 0;
  uRamf6800850 = 0x3ff0000;
  uRamf6800854 = 0xa0;
  return;
}


```

## Function: `ark_disp_config_tvenc_cvbs_mode` (@ 802e0ed0)

```c

void ark_disp_config_tvenc_cvbs_mode(int param_1)

{
  if (param_1 == 1) {
    uRamf68002b0 = uRamf68002b0 | 2;
    ark_disp_tvenc_cvbsss_init_ntsc();
  }
  else if (param_1 == 0) {
    uRamf68002b0 = uRamf68002b0 & 0xfffffffd;
    ark_disp_tvenc_cvbs_init_pal();
  }
  uRamf68002b0 = uRamf68002b0 | 0x101;
  return;
}


```

## Function: `ark_disp_config_tvenc_cvbs_clk` (@ 802e0f34)

```c

void ark_disp_config_tvenc_cvbs_clk(void)

{
  SetDDSFrequency(0xd8);
  uRamf6300054 = uRamf6300054 & 0x1ffffff;
  uRamf6300068 = uRamf6300068 & 0xe00fffff | 0x14200000;
  return;
}


```

## Function: `ark_disp_select_tvenc_itu656out_pad` (@ 802e0f70)

```c

void ark_disp_select_tvenc_itu656out_pad(void)

{
  uRamf63001c0 = uRamf63001c0 & 0xff | 0x77777700;
  uRamf63001c4 = uRamf63001c4 & 0xffff00ff | 0x7700;
  uRamf63001cc = uRamf63001cc & 0xffffff0f | 0x70;
  return;
}


```

## Function: `ark_disp_select_tvenc_vga_pad` (@ 802e0fcc)

```c

void ark_disp_select_tvenc_vga_pad(void)

{
  uRamf63001cc = uRamf63001cc & 0xffff00ff | 0x5500;
  return;
}


```

## Function: `ark_disp_config_tvenc_vga_timing` (@ 802e0ff0)

```c

void ark_disp_config_tvenc_vga_timing(int param_1)

{
  param_1 = param_1 * 0x20;
  uRamf68002b4 = (*(int *)(&UNK_805e66a0 + param_1) + -1) * 0x400 |
                 (*(int *)(&UNK_805e66a8 + param_1) + -1) * 0x100000 |
                 *(int *)(&UNK_805e66a4 + param_1) - 1U;
  uRamf68002b8 = (*(int *)(&UNK_805e66b4 + param_1) - 1U) * 0x2000 |
                 (*(int *)(&UNK_805e66b0 + param_1) + -1) * 0x80000 |
                 *(int *)(&UNK_805e6698 + param_1) - 1U;
  uRamf68002bc = *(int *)(&UNK_805e66ac + param_1) - 1U |
                 (*(int *)(&UNK_805e669c + param_1) + -1) * 0x400;
  uRamf68002c4 = *(int *)(&UNK_805e66b4 + param_1) - 1U >> 1;
  return;
}


```

## Function: `ark_disp_enable_tvenc_vga_dac` (@ 802e107c)

```c

void ark_disp_enable_tvenc_vga_dac(void)

{
  uRamf6300140 = uRamf6300140 | 0x180000;
  uRamf6300144 = uRamf6300144 | 0x420039;
  return;
}


```

## Function: `ark_disp_config_tvenc_vga_mode` (@ 802e10a4)

```c

void ark_disp_config_tvenc_vga_mode(void)

{
  uRamf68002b0 = 0x80000001;
  uRamf6800304 = 1;
  return;
}


```

## Function: `ark_disp_select_tvenc_ypbpr_clk` (@ 802e10e4)

```c

void ark_disp_select_tvenc_ypbpr_clk(undefined4 param_1,undefined4 param_2)

{
  undefined4 uVar1;
  
  switch(param_1) {
  case 1:
    printk(&UNK_80530148);
    return;
  case 2:
    printk(&UNK_80530148);
    return;
  case 4:
    switch(param_2) {
    case 0:
      SetDDSFrequency(0x129);
      uVar1 = GetDDSFrequency();
      printk(&UNK_8053015c,uVar1);
      printk(&UNK_80530168);
      uRamf6300068 = uRamf6300068 & 0xff0fffff | 0x400000;
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0xac000000;
      return;
    case 1:
      SetDDSFrequency(0x129);
      uVar1 = GetDDSFrequency();
      printk(&UNK_8053015c,uVar1);
      printk(&UNK_8053017c);
      uRamf6300068 = uRamf6300068 & 0xff0fffff | 0x400000;
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x96000000;
      return;
    case 2:
      SetDDSFrequency(0x129);
      uVar1 = GetDDSFrequency();
      printk(&UNK_8053015c,uVar1);
      printk(&UNK_8053018c);
      uRamf6300068 = uRamf6300068 & 0xff0fffff | 0x400000;
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x88000000;
      return;
    case 3:
      SetDDSFrequency(0x129);
      uVar1 = GetDDSFrequency();
      printk(&UNK_8053015c,uVar1);
      printk(&UNK_805301a0);
      uRamf6300068 = uRamf6300068 & 0xff0fffff | 0x400000;
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x84000000;
      return;
    }
    break;
  case 8:
    printk(&UNK_80530148);
  }
  return;
}


```

## Function: `ark_disp_config_tvenc_ypbpr_clk` (@ 802e12f4)

```c

void ark_disp_config_tvenc_ypbpr_clk
               (undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  switch(param_1) {
  case 0:
  case 1:
    ark_disp_select_tvenc_ypbpr_clk(4,0,param_3,param_4,param_4);
    return;
  case 2:
  case 3:
    ark_disp_select_tvenc_ypbpr_clk(4,1,param_3,param_4,param_4);
    return;
  case 4:
  case 5:
  case 6:
  case 7:
  case 8:
    ark_disp_select_tvenc_ypbpr_clk(4,2,param_3,param_4,param_4);
    return;
  case 9:
  case 10:
    ark_disp_select_tvenc_ypbpr_clk(4,3,param_3,param_4,param_4);
  }
  return;
}


```

## Function: `ark_disp_config_tvenc_cvbs_timing` (@ 802e1370)

```c

void ark_disp_config_tvenc_cvbs_timing(int param_1)

{
  uint uVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  
  param_1 = param_1 * 0x14;
  iVar4 = *(int *)(&UNK_805e67a0 + param_1);
  iVar3 = *(int *)(&UNK_805e6798 + param_1);
  iVar2 = *(int *)(&UNK_805e67a4 + param_1);
  uVar1 = *(uint *)(&UNK_805e679c + param_1);
  printk(&UNK_805301b4);
  iRamf68002b4 = (iVar4 + -1) * 0x100000;
  uRamf68002b8 = iVar3 - 1U | (iVar2 - 1U) * 0x2000;
  iRamf68002bc = ((uVar1 >> 1) - 1) * 0x400;
  uRamf68002c4 = iVar2 - 1U >> 1;
  uRamf68003ac = 0x27;
  return;
}


```

## Function: `ark_disp_config_tvenc_itu656out_timing` (@ 802e13ec)

```c

void ark_disp_config_tvenc_itu656out_timing(int param_1)

{
  uint uVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  
  param_1 = param_1 * 0x14;
  iVar4 = *(int *)(&UNK_805e67c8 + param_1);
  iVar3 = *(int *)(&UNK_805e67c0 + param_1);
  iVar2 = *(int *)(&UNK_805e67cc + param_1);
  uVar1 = *(uint *)(&UNK_805e67c4 + param_1);
  printk(&UNK_805301c0);
  iRamf68002b4 = (iVar4 + -1) * 0x100000;
  uRamf68002b8 = iVar3 - 1U | (iVar2 - 1U) * 0x2000;
  iRamf68002bc = ((uVar1 >> 1) - 1) * 0x400;
  uRamf68002c4 = iVar2 - 1U >> 1;
  return;
}


```

## Function: `ark_disp_config_tvenc_itu656out_mode` (@ 802e1460)

```c

void ark_disp_config_tvenc_itu656out_mode(uint param_1)

{
  if (1 < param_1) {
    printk(&UNK_805301cc);
  }
  uRamf68002b0 = *(int *)(&UNK_805e67d0 + param_1 * 0x14) << 1 | 0x181;
  return;
}


```

## Function: `ark_disp_select_tvenc_vga_clk` (@ 802e14a8)

```c

void ark_disp_select_tvenc_vga_clk(undefined4 param_1,undefined4 param_2)

{
  undefined4 uVar1;
  
  switch(param_1) {
  case 1:
    printk(&UNK_80530148);
    return;
  case 2:
    printk(&UNK_80530148);
    return;
  case 4:
    uRamf6300068 = uRamf6300068 & 0xff0fffff | 0x400000;
    switch(param_2) {
    case 0:
      SetDDSFrequency(200);
      uVar1 = GetDDSFrequency();
      printk(&UNK_805301e0,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x90000000;
      return;
    case 1:
      SetDDSFrequency(200);
      uVar1 = GetDDSFrequency();
      printk(&UNK_805301fc,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x8a000000;
      return;
    case 2:
      SetDDSFrequency(0xc3);
      uVar1 = GetDDSFrequency();
      printk(&UNK_80530214,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x86000000;
      return;
    case 3:
      SetDDSFrequency(0x129);
      uVar1 = GetDDSFrequency();
      printk(&UNK_8053022c,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x88000000;
      return;
    case 4:
      SetDDSFrequency(0xd8);
      uVar1 = GetDDSFrequency();
      printk(&UNK_80530248,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x84000000;
      return;
    case 5:
      SetDDSFrequency(0x134);
      uVar1 = GetDDSFrequency();
      printk(&UNK_80530260,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x84000000;
      return;
    case 6:
      SetDDSFrequency(0x10e);
      uVar1 = GetDDSFrequency();
      printk(&UNK_80530278,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x84000000;
      return;
    case 7:
      SetDDSFrequency(0x129);
      uVar1 = GetDDSFrequency();
      printk(&UNK_80530290,uVar1);
      uRamf6300054 = uRamf6300054 & 0x81ffffff | 0x84000000;
      return;
    }
    break;
  case 8:
    printk(&UNK_80530148);
  }
  return;
}


```

## Function: `ark_disp_config_tvenc_vga_clk` (@ 802e1758)

```c

void ark_disp_config_tvenc_vga_clk
               (undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  switch(param_1) {
  case 0:
    ark_disp_select_tvenc_vga_clk(4,0,param_3,param_4,param_4);
    return;
  case 1:
    ark_disp_select_tvenc_vga_clk(4,1,param_3,param_4,param_4);
    return;
  case 2:
    ark_disp_select_tvenc_vga_clk(4,2,param_3,param_4,param_4);
    return;
  case 3:
    ark_disp_select_tvenc_vga_clk(4,4,param_3,param_4,param_4);
    return;
  case 4:
    ark_disp_select_tvenc_vga_clk(4,5,param_3,param_4,param_4);
    return;
  case 5:
    ark_disp_select_tvenc_vga_clk(4,6,param_3,param_4,param_4);
    return;
  case 6:
    ark_disp_select_tvenc_vga_clk(4,7,param_3,param_4,param_4);
    break;
  case 7:
    ark_disp_select_tvenc_vga_clk(4,3,param_3,param_4,param_4);
    return;
  }
  return;
}


```

## Function: `ark_disp_tvenc_reset` (@ 802e1808)

```c

void ark_disp_tvenc_reset(void)

{
  uRamf6300140 = uRamf6300140 & 0xffe7ffff;
  uRamf6300144 = uRamf6300144 & 0xff3d7fc6;
  uRamf6800304 = uRamf6800304 & 0xfffffffe;
  uRamf68002b0 = 0;
  return;
}


```

## Function: `ark_disp_set_tvenc_backcolor` (@ 802e1850)

```c

void ark_disp_set_tvenc_backcolor(int param_1,int param_2,uint param_3)

{
  uRamf68002cc = param_3 | param_2 << 8 | param_1 << 0x10;
  return;
}


```

## Function: `ark_disp_config_tvenc_interlace_out` (@ 802e1868)

```c

void ark_disp_config_tvenc_interlace_out(int param_1)

{
  if (param_1 == 0) {
    uRamf68002b0 = uRamf68002b0 & 0xfffffeff;
  }
  else {
    uRamf68002b0 = uRamf68002b0 | 0x100;
  }
  return;
}


```

## Function: `ark_disp_set_tvenc_en` (@ 802e1888)

```c

void ark_disp_set_tvenc_en(undefined4 param_1,int param_2)

{
  if (param_2 == 0) {
    uRamf6300144 = uRamf6300144 & 0xffffffc7;
  }
  else {
    uRamf6300144 = uRamf6300144 | 0x38;
  }
  return;
}


```

## Function: `ark_disp_init_tvenc_ypbpr` (@ 802e18a8)

```c

void ark_disp_init_tvenc_ypbpr(undefined4 param_1)

{
  ark_disp_tvenc_reset();
  ark_disp_config_tvenc_ypbpr_timing(param_1);
  ark_disp_config_ypbpr_mode(param_1);
  ark_disp_config_tvenc_interlace_out(0);
  ark_disp_config_tvenc_ypbpr_clk(param_1);
  ark_disp_enable_ypbpr_dac();
  return;
}


```

## Function: `ark_disp_init_tvenc_cvbs` (@ 802e18dc)

```c

void ark_disp_init_tvenc_cvbs(undefined4 param_1)

{
  ark_disp_tvenc_reset();
  ark_disp_config_tvenc_cvbs_timing(param_1);
  ark_disp_config_tvenc_cvbs_mode(param_1);
  ark_disp_config_tvenc_interlace_out(0);
  ark_disp_config_tvenc_cvbs_clk();
  ark_disp_enable_tvenc_cvbs_dac();
  return;
}


```

## Function: `ark_disp_init_tvenc_itu656out` (@ 802e190c)

```c

void ark_disp_init_tvenc_itu656out(undefined4 param_1)

{
  ark_disp_select_tvenc_itu656out_pad();
  ark_disp_config_tvenc_itu656out_timing(param_1);
  ark_disp_config_tvenc_itu656out_mode(param_1);
  return;
}


```

## Function: `ark_disp_set_tvenc_itu656out` (@ 802e192c)

```c

void ark_disp_set_tvenc_itu656out(int param_1)

{
  if (param_1 == 0) {
    printk(&UNK_805302ac);
    ark_disp_init_tvenc_itu656out(0);
    return;
  }
  if (param_1 != 1) {
    return;
  }
  printk(&UNK_805302bc);
  ark_disp_init_tvenc_itu656out(1);
  return;
}


```

## Function: `ark_disp_init_tvenc_vga` (@ 802e1974)

```c

void ark_disp_init_tvenc_vga(undefined4 param_1)

{
  ark_disp_select_tvenc_vga_pad();
  ark_disp_config_tvenc_vga_timing(param_1);
  ark_disp_config_tvenc_vga_mode();
  ark_disp_config_tvenc_vga_clk(param_1);
  ark_disp_enable_tvenc_vga_dac();
  return;
}


```

## Function: `ark_disp_set_tvenc_vga` (@ 802e199c)

```c

void ark_disp_set_tvenc_vga(undefined4 param_1)

{
  switch(param_1) {
  case 0:
    printk(&UNK_805302cc);
    ark_disp_init_tvenc_vga(0);
    return;
  case 1:
    printk(&UNK_805302dc);
    ark_disp_init_tvenc_vga(1);
    return;
  case 2:
    printk(&UNK_805302ec);
    ark_disp_init_tvenc_vga(2);
    return;
  case 3:
    printk(&UNK_80530300);
    ark_disp_init_tvenc_vga(3);
  }
  return;
}


```

## Function: `ark_disp_set_tvenc_out_mode` (@ 802e1a1c)

```c

undefined4 ark_disp_set_tvenc_out_mode(int param_1)

{
  switch(param_1) {
  case 0:
  case 1:
  case 2:
  case 3:
  case 4:
  case 5:
  case 6:
  case 7:
  case 8:
  case 9:
  case 10:
    ark_disp_init_tvenc_ypbpr();
    return 0;
  case 0xb:
  case 0xc:
    ark_disp_init_tvenc_cvbs(param_1 + -0xb);
    return 0;
  case 0xd:
  case 0xe:
    ark_disp_init_tvenc_itu656out(param_1 + -0xd);
    return 0;
  case 0xf:
  case 0x10:
  case 0x11:
  case 0x12:
  case 0x13:
  case 0x14:
  case 0x15:
  case 0x16:
    ark_disp_init_tvenc_vga(param_1 + -0xf);
    return 0;
  default:
    return 0xffffffff;
  }
}


```

## Function: `ark_disp_fb_is_osd_window` (@ 802e1acc)

```c

bool ark_disp_fb_is_osd_window(int param_1)

{
  return *(int *)(*(int *)(param_1 + 0x244) + 0xd4) == 0;
}


```

## Function: `ark_disp_fb_pixfmt_is_rgb` (@ 802e1ae0)

```c

bool ark_disp_fb_pixfmt_is_rgb(int param_1)

{
  return *(int *)(*(int *)(param_1 + 0x244) + 0xdc) - 6U < 9;
}


```

## Function: `ark_disp_fb_setcolreg` (@ 802e1afc)

```c

undefined4
ark_disp_fb_setcolreg(uint param_1,int param_2,int param_3,int param_4,int param_5,int param_6)

{
  int iVar1;
  uint uVar2;
  
  iVar1 = ark_disp_fb_is_osd_window(param_6);
  if (iVar1 == 0 || 0xff < param_1) {
    return 0xffffffea;
  }
  iVar1 = *(int *)(param_6 + 0x3c);
  if ((iVar1 == 0x10 || (iVar1 - 4U & 0xfffffffb) == 0) && (*(int *)(param_6 + 0x74) != 0)) {
    return 0xffffffea;
  }
  if (*(int *)(param_6 + 0xe4) == 2) {
    param_2 = (param_2 << (*(uint *)(param_6 + 0x48) & 0xff)) - param_2;
    param_3 = (param_3 << (*(uint *)(param_6 + 0x54) & 0xff)) - param_3;
    param_4 = (param_4 << (*(uint *)(param_6 + 0x60) & 0xff)) - param_4;
    uVar2 = ((param_5 << (*(uint *)(param_6 + 0x6c) & 0xff)) - param_5) + 0x7fffU >> 0x10;
  }
  else {
    if (*(int *)(param_6 + 0xe4) != 2) {
      return 0;
    }
    param_2 = param_2 * 0xff;
    param_3 = param_3 * 0xff;
    param_4 = param_4 * 0xff;
    uVar2 = 0;
  }
  if (0xf < param_1) {
    return 0xffffffea;
  }
  uVar2 = (param_2 + 0x7fffU >> 0x10) << (*(uint *)(param_6 + 0x44) & 0xff) |
          (param_3 + 0x7fffU >> 0x10) << (*(uint *)(param_6 + 0x50) & 0xff) |
          (param_4 + 0x7fffU >> 0x10) << (*(uint *)(param_6 + 0x5c) & 0xff) |
          uVar2 << (*(uint *)(param_6 + 0x68) & 0xff);
  if ((iVar1 != 0x18) && (iVar1 != 0x20)) {
    if (iVar1 != 0x10) {
      return 0;
    }
    *(short *)(*(int *)(param_6 + 0x238) + param_1 * 2) = (short)uVar2;
    return 0;
  }
  *(uint *)(*(int *)(param_6 + 0x238) + param_1 * 4) = uVar2;
  return 0;
}


```

## Function: `ark_disp_fb_window_will_fit_framebuffer` (@ 802e1c84)

```c

bool ark_disp_fb_window_will_fit_framebuffer(int param_1,uint param_2)

{
  uint uVar1;
  
  uVar1 = ((*(int *)(param_1 + 0x18) * *(int *)(param_1 + 8) + 7U >> 3) + 0x1f >> 5) *
          *(int *)(param_1 + 0xc) * 0x20;
  return uVar1 < param_2 || uVar1 - param_2 == 0;
}


```

## Function: `ark_disp_fb_check_var` (@ 802e1cbc)

```c

undefined4 ark_disp_fb_check_var(uint *param_1,int param_2)

{
  int iVar1;
  undefined4 uVar2;
  int extraout_r1;
  int extraout_r1_00;
  uint uVar3;
  uint uVar4;
  uint uVar5;
  uint uVar6;
  bool bVar7;
  bool bVar8;
  
  uVar4 = *param_1;
  if ((((uVar4 != 0) && (uVar3 = param_1[1], uVar3 != 0)) && (uVar6 = param_1[2], uVar6 != 0)) &&
     (uVar5 = param_1[3], uVar5 != 0)) {
    switch(param_1[6]) {
    case 1:
    case 2:
    case 4:
    case 8:
    case 0x10:
    case 0x18:
    case 0x20:
      goto code_r0x802e1da4;
    default:
      return 0xffffffea;
    }
  }
  *param_1 = 0;
  param_1[1] = 0;
  param_1[2] = 0;
  param_1[3] = 0;
  return 0;
code_r0x802e1da4:
  bVar8 = uVar5 <= uVar3;
  bVar7 = uVar3 == uVar5;
  if (!bVar8 || bVar7) {
    bVar8 = uVar6 <= uVar4;
    bVar7 = uVar4 == uVar6;
  }
  if (bVar8 && !bVar7) {
    return 0xffffffea;
  }
  if (uVar6 - uVar4 < param_1[4]) {
    return 0xffffffea;
  }
  uVar6 = param_1[5];
  if (uVar5 - uVar3 < uVar6) {
    return 0xffffffea;
  }
  if (uVar4 != *(uint *)(*(int *)(param_2 + 0x244) + 0xe0)) {
    return 0xffffffea;
  }
  if (uVar3 != *(uint *)(*(int *)(param_2 + 0x244) + 0xe4)) {
    return 0xffffffea;
  }
  if ((*(short *)(param_2 + 0xe8) != 0) && (__aeabi_uidivmod(param_1[4]), extraout_r1 != 0)) {
    return 0xffffffea;
  }
  if ((*(short *)(param_2 + 0xea) != 0) && (__aeabi_uidivmod(uVar6), extraout_r1_00 != 0)) {
    return 0xffffffea;
  }
  iVar1 = ark_disp_fb_window_will_fit_framebuffer(param_1,*(undefined4 *)(param_2 + 0xd8));
  if (iVar1 == 0) {
    uVar2 = 0xffffffea;
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}


```

## Function: `ark_disp_fb_ioctl` (@ 802e1e84)

```c

undefined4 ark_disp_fb_ioctl(int param_1,undefined *param_2,uint param_3)

{
  undefined4 uVar1;
  int iVar2;
  uint uVar3;
  uint uVar4;
  uint uVar5;
  int *piVar6;
  int iVar7;
  undefined4 auStack_58 [3];
  undefined4 uStack_4c;
  int iStack_48;
  undefined4 uStack_44;
  undefined4 uStack_40;
  undefined4 uStack_3c;
  undefined4 uStack_38;
  int iStack_14;
  
  piVar6 = *(int **)(param_1 + 0x244);
  iVar7 = *piVar6;
  if (param_2 == (undefined *)0x40104f2a) {
    if ((iVar7 == 4) && (iVar7 = ark_carback_get_status(), iVar7 != 0)) {
      printk(&UNK_805303b8);
    }
    else {
      if ((*piVar6 != 2) || (iVar7 = ark_carback_get_status(), iVar7 == 0)) {
        uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
        uVar3 = param_3 + 0x10;
        uVar4 = uVar3;
        if (param_3 < 0xfffffff0) {
          uVar4 = uVar3 - (uVar5 + 1);
        }
        if (param_3 < 0xfffffff0 && uVar3 <= uVar5) {
          uVar5 = 0;
        }
        if (uVar5 == 0) {
          iVar7 = __copy_from_user(&uStack_4c,param_3,0x10);
          if (iVar7 != 0) {
            return 0xfffffff2;
          }
          piVar6[2] = 0;
          uVar1 = ark_fb_set_window_addr(piVar6,&uStack_4c);
          return uVar1;
        }
        __memzero(&uStack_4c,0x10,uVar4);
        return 0xfffffff2;
      }
      printk(&UNK_805303e4);
    }
    return 0;
  }
  if (param_2 < (undefined *)0x40104f2b) {
    if (param_2 == (undefined *)0x40024f31) {
      uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
      uVar3 = param_3 + 2;
      uVar4 = uVar3;
      if (param_3 < 0xfffffffe) {
        uVar4 = uVar3 - (uVar5 + 1);
      }
      if (param_3 < 0xfffffffe && uVar3 <= uVar5) {
        uVar5 = 0;
      }
      if (uVar5 == 0) {
        iVar7 = __copy_from_user(&uStack_4c,param_3,2);
        if ((iVar7 == 0) && ((uStack_4c & 0xff) < 5)) {
          ark_disp_set_osd_alpha(uStack_4c & 0xff,uStack_4c._1_1_);
          *(undefined1 *)((int)piVar6 + 0x10d) = uStack_4c._1_1_;
          return 0;
        }
      }
      else {
        __memzero(&uStack_4c,2,uVar4);
      }
      return 0xfffffff2;
    }
    if (param_2 < (undefined *)0x40024f32) {
      if (param_2 == (undefined *)0x4f2b) {
        if (((iVar7 == 4) || (piVar6[2] == 1)) && (iVar7 = ark_carback_get_status(), iVar7 != 0)) {
          printk(&UNK_80530450);
          return 0;
        }
        if ((*piVar6 == 2) && (iVar7 = ark_carback_get_status(), iVar7 != 0)) {
          printk(&UNK_80530478);
          return 0;
        }
        ark_fb_show_window(piVar6);
        return 0;
      }
      if (param_2 < (undefined *)0x4f2c) {
        if (param_2 == (undefined *)0x4f26) {
code_r0x802e204c:
          uVar1 = ark_disp_wait_frame_sync_interrupt(piVar6);
          return uVar1;
        }
      }
      else {
        if (param_2 == (undefined *)0x4f2c) {
          if ((iVar7 == 4) && (iVar7 = ark_carback_get_status(), iVar7 != 0)) {
            printk(&UNK_805304b0);
            return 0;
          }
          ark_fb_hide_window(piVar6);
          return 0;
        }
        if (param_2 == (undefined *)0x4f30) {
          ark_disp_set_osd_data_addr(0,piVar6[iVar7 * -0x147 + 0xd]);
          iVar7 = 0;
          do {
            ark_disp_set_osd_format(iVar7,6,0,0);
            iVar7 = iVar7 + 1;
          } while (iVar7 != 3);
          return 0;
        }
      }
    }
    else {
      if (param_2 == (undefined *)0x40054f2f) {
        uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
        uVar3 = param_3 + 5;
        uVar4 = uVar3;
        if (param_3 < 0xfffffffb) {
          uVar4 = uVar3 - (uVar5 + 1);
        }
        if (param_3 < 0xfffffffb && uVar3 <= uVar5) {
          uVar5 = 0;
        }
        if (uVar5 == 0) {
          iVar7 = __copy_from_user(&uStack_4c,param_3,5);
          if (iVar7 == 0) {
            return 0;
          }
        }
        else {
          __memzero(&uStack_4c,5,uVar4);
        }
        return 0xfffffff2;
      }
      if (param_2 < (undefined *)0x40054f30) {
        if (param_2 == (undefined *)0x40044620) goto code_r0x802e204c;
      }
      else {
        if (param_2 == (undefined *)0x400c4f28) {
          uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          uVar3 = param_3 + 0xc;
          uVar4 = uVar3;
          if (param_3 < 0xfffffff4) {
            uVar4 = uVar3 - (uVar5 + 1);
          }
          if (param_3 < 0xfffffff4 && uVar3 <= uVar5) {
            uVar5 = 0;
          }
          if (uVar5 == 0) {
            iVar7 = __copy_from_user(&uStack_4c,param_3,0xc);
            if (iVar7 != 0) {
              return 0xfffffff2;
            }
            uVar1 = ark_fb_set_color_key(piVar6,&uStack_4c);
            return uVar1;
          }
          __memzero(&uStack_4c,0xc,uVar4);
          return 0xfffffff2;
        }
        if (param_2 == (undefined *)0x40104f29) {
          uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          uVar3 = param_3 + 0x10;
          uVar4 = uVar3;
          if (param_3 < 0xfffffff0) {
            uVar4 = uVar3 - (uVar5 + 1);
          }
          if (param_3 < 0xfffffff0 && uVar3 <= uVar5) {
            uVar5 = 0;
          }
          if (uVar5 == 0) {
            iVar7 = __copy_from_user(&uStack_4c,param_3,0x10);
            if (iVar7 != 0) {
              return 0xfffffff2;
            }
            uVar1 = ark_fb_set_blend(piVar6,&uStack_4c);
            return uVar1;
          }
          __memzero(&uStack_4c,0x10,uVar4);
          return 0xfffffff2;
        }
      }
    }
  }
  else {
    if (param_2 == (undefined *)0x403c4f37) {
      iVar7 = ark_carback_get_status();
      if (iVar7 != 0) {
        printk(&UNK_80530370);
        return 0;
      }
      uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
      uVar3 = param_3 + 0x3c;
      uVar4 = uVar3;
      if (param_3 < 0xffffffc4) {
        uVar4 = uVar3 - (uVar5 + 1);
      }
      if (param_3 < 0xffffffc4 && uVar3 <= uVar5) {
        uVar5 = 0;
      }
      if (uVar5 == 0) {
        iVar7 = __copy_from_user(&uStack_4c,param_3,0x3c);
        if (iVar7 == 0) {
          piVar6[2] = 1;
          auStack_58[0] = uStack_40;
          printk(&UNK_805303a0,uStack_3c,uStack_38,uStack_44);
          uVar1 = ark_video_update_window(piVar6,&uStack_4c);
          return uVar1;
        }
        return 0xfffffff2;
      }
      __memzero(&uStack_4c,0x3c,uVar4);
      return 0xfffffff2;
    }
    if (param_2 < (undefined *)0x403c4f38) {
      if (param_2 == (undefined *)0x40144f34) {
        uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
        uVar3 = param_3 + 0x14;
        uVar4 = uVar3;
        if (param_3 < 0xffffffec) {
          uVar4 = uVar3 - (uVar5 + 1);
        }
        if (param_3 < 0xffffffec && uVar3 <= uVar5) {
          uVar5 = 0;
        }
        if (uVar5 == 0) {
          iVar7 = __copy_from_user(&uStack_4c,param_3,0x14);
          if (((iVar7 == 0) && (uStack_4c < 5)) &&
             (iVar7 = ark_disp_set_vde_cfg(&uStack_4c), iVar7 == 0)) {
            return 0;
          }
        }
        else {
          __memzero(&uStack_4c,0x14,uVar4);
        }
        return 0xfffffff2;
      }
      if (param_2 < (undefined *)0x40144f35) {
        if (param_2 == (undefined *)0x40104f38) {
          iVar7 = ark_carback_get_status();
          if (iVar7 != 0) {
            printk(&UNK_80530420);
            return 0;
          }
          uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          uVar3 = param_3 + 0x10;
          uVar4 = uVar3;
          if (param_3 < 0xfffffff0) {
            uVar4 = uVar3 - (uVar5 + 1);
          }
          if (param_3 < 0xfffffff0 && uVar3 <= uVar5) {
            uVar5 = 0;
          }
          if (uVar5 == 0) {
            iVar7 = __copy_from_user(&uStack_4c,param_3,0x10);
            if (iVar7 != 0) {
              return 0xfffffff2;
            }
            piVar6[2] = 1;
            uVar1 = ark_fb_set_video_window_addr(piVar6,&uStack_4c);
            return uVar1;
          }
          __memzero(&uStack_4c,0x10,uVar4);
          return 0xfffffff2;
        }
      }
      else {
        if (param_2 == (undefined *)0x403c4f27) {
          if ((iVar7 == 4) && (iVar7 = ark_carback_get_status(), iVar7 != 0)) {
            printk(&UNK_80530314);
          }
          else {
            if ((*piVar6 != 2) || (iVar7 = ark_carback_get_status(), iVar7 == 0)) {
              uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
              uVar3 = param_3 + 0x3c;
              uVar4 = uVar3;
              if (param_3 < 0xffffffc4) {
                uVar4 = uVar3 - (uVar5 + 1);
              }
              if (param_3 < 0xffffffc4 && uVar3 <= uVar5) {
                uVar5 = 0;
              }
              if (uVar5 == 0) {
                iVar7 = __copy_from_user(&uStack_4c,param_3,0x3c);
                if (iVar7 != 0) {
                  return 0xfffffff2;
                }
                piVar6[2] = 0;
                piVar6[0x146] = iStack_14;
                uVar1 = ark_fb_update_window(piVar6,&uStack_4c);
                return uVar1;
              }
              __memzero(&uStack_4c,0x3c,uVar4);
              return 0xfffffff2;
            }
            printk(&UNK_8053033c);
          }
          return 0;
        }
        if (param_2 == (undefined *)0x403c4f35) {
          uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          uVar3 = param_3 + 0x3c;
          uVar4 = uVar3;
          if (param_3 < 0xffffffc4) {
            uVar4 = uVar3 - (uVar5 + 1);
          }
          if (param_3 < 0xffffffc4 && uVar3 <= uVar5) {
            uVar5 = 0;
          }
          if (uVar5 == 0) {
            iVar2 = __copy_from_user(&uStack_4c,param_3,0x3c);
            if (iVar2 == 0) {
              if (iVar7 < 3) {
                ark_disp_set_osd_win_point(iVar7,uStack_4c,iStack_48);
              }
              else {
                ark_disp_set_video_win_point(iVar7 + -3,uStack_4c,iStack_48);
              }
              piVar6[0x40] = uStack_4c;
              piVar6[0x41] = iStack_48;
              return 0;
            }
          }
          else {
            __memzero(&uStack_4c,0x3c,uVar4);
          }
          return 0xfffffff2;
        }
      }
    }
    else {
      if (param_2 == &UNK_80104f2e) {
        ark_fb_get_blend(piVar6,&uStack_4c);
        uVar4 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
        if (param_3 < 0xfffffff0 && param_3 + 0x10 <= uVar4) {
          uVar4 = 0;
        }
        if ((uVar4 == 0) && (iVar7 = __copy_to_user(param_3,&uStack_4c,0x10), iVar7 == 0)) {
          return 0;
        }
        return 0xfffffff2;
      }
      if (&UNK_80104f2e < param_2) {
        if (param_2 == &UNK_80104f36) {
          ark_fb_get_window_addr(piVar6,&uStack_4c);
          uVar4 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          if (param_3 < 0xfffffff0 && param_3 + 0x10 <= uVar4) {
            uVar4 = 0;
          }
          if ((uVar4 == 0) && (iVar7 = __copy_to_user(param_3,&uStack_4c,0x10), iVar7 == 0)) {
            return 0;
          }
          return 0xfffffff2;
        }
        if (param_2 == (undefined *)0xc0144f33) {
          uVar5 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          uVar3 = param_3 + 0x14;
          uVar4 = uVar3;
          if (param_3 < 0xffffffec) {
            uVar4 = uVar3 - (uVar5 + 1);
          }
          if (param_3 < 0xffffffec && uVar3 <= uVar5) {
            uVar5 = 0;
          }
          if (uVar5 == 0) {
            iVar7 = __copy_from_user(&uStack_4c,param_3,0x14);
            if (((iVar7 == 0) && (uStack_4c < 5)) &&
               (iVar7 = ark_disp_get_vde_cfg(&uStack_4c), iVar7 == 0)) {
              uVar4 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
              if (param_3 < 0xffffffec && param_3 + 0x14 <= uVar4) {
                uVar4 = 0;
              }
              if ((uVar4 == 0) && (iVar7 = __copy_to_user(param_3,&uStack_4c,0x14), iVar7 == 0)) {
                return 0;
              }
            }
          }
          else {
            __memzero(&uStack_4c,0x14,uVar4);
          }
          return 0xfffffff2;
        }
      }
      else {
        if (param_2 == &UNK_80044f39) {
          uVar4 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          if (param_3 < 0xfffffffc && param_3 + 4 <= uVar4) {
            uVar4 = 0;
          }
          if ((uVar4 == 0) &&
             (uStack_4c = iVar7, iVar7 = __copy_to_user(param_3,&uStack_4c,4), iVar7 == 0)) {
            return 0;
          }
          return 0xfffffff2;
        }
        if (param_2 == &UNK_800c4f2d) {
          ark_fb_get_color_key(piVar6,&uStack_4c);
          uVar4 = *(uint *)(((uint)auStack_58 & 0xffffe000) + 8);
          if (param_3 < 0xfffffff4 && param_3 + 0xc <= uVar4) {
            uVar4 = 0;
          }
          if ((uVar4 == 0) && (iVar7 = __copy_to_user(param_3,&uStack_4c,0xc), iVar7 == 0)) {
            return 0;
          }
          return 0xfffffff2;
        }
      }
    }
  }
  return 0xffffffea;
}


```

## Function: `ark_disp_fb_pan_display` (@ 802e2900)

```c

/* WARNING: Removing unreachable block (ram,0x802e29f4) */

undefined4 ark_disp_fb_pan_display(int param_1,int param_2)

{
  int iVar1;
  int iVar2;
  int extraout_r1;
  int extraout_r1_00;
  undefined4 *puVar3;
  uint uVar4;
  
  iVar1 = iRam805fd0c0;
  puVar3 = *(undefined4 **)(param_2 + 0x244);
  if (iRam805fd0c0 == 0) {
    return 0xfffffff2;
  }
  if ((uint)(*(int *)(param_2 + 0x2c) - *(int *)(param_2 + 0x24)) < *(uint *)(param_1 + 0x10)) {
    return 0xffffffea;
  }
  uVar4 = *(uint *)(param_1 + 0x14);
  if ((uint)(*(int *)(param_2 + 0x30) - *(int *)(param_2 + 0x28)) < uVar4) {
    return 0xffffffea;
  }
  if ((*(short *)(param_2 + 0xe8) != 0) &&
     (__aeabi_uidivmod(*(uint *)(param_1 + 0x10)), extraout_r1 != 0)) {
    return 0xffffffea;
  }
  if ((*(short *)(param_2 + 0xea) != 0) && (__aeabi_uidivmod(uVar4), extraout_r1_00 != 0)) {
    return 0xffffffea;
  }
  iVar2 = ark_disp_fb_is_osd_window(param_2);
  if (iVar2 == 0) {
    return 0xffffffea;
  }
  iVar2 = ark_disp_fb_pixfmt_is_rgb(param_2);
  if (iVar2 == 0) {
    return 0xffffffea;
  }
  disableIRQinterrupts();
  iVar2 = *(int *)(param_1 + 0x14);
  *(int *)(param_2 + 0x38) = iVar2;
  iVar2 = *(int *)(param_2 + 0xf0) * iVar2 + *(int *)(param_2 + 0xd4);
  ark_disp_set_next_buf_start_addr(*puVar3,iVar2);
  if (*(int *)(iVar1 + 0x1c4c) != 0) {
    ark_disp_set_gui_tvout_frame_addr(iVar2);
  }
  return 0;
}


```

## Function: `ark_disp_fb_set_par` (@ 802e2a40)

```c

undefined4 ark_disp_fb_set_par(int param_1)

{
  int iVar1;
  undefined4 *puVar2;
  uint uVar3;
  int iVar4;
  undefined4 uVar5;
  int iVar6;
  undefined4 uStack_a4;
  undefined4 uStack_a0;
  int iStack_88;
  int iStack_84;
  int iStack_80;
  int iStack_20;
  
  puVar2 = *(undefined4 **)(param_1 + 0x244);
  if ((((*(int *)(param_1 + 0x24) == 0) || (*(int *)(param_1 + 0x28) == 0)) ||
      (*(int *)(param_1 + 0x2c) == 0)) || (*(int *)(param_1 + 0x30) == 0)) {
    ark_disp_set_layer_en(*puVar2,0);
    uVar5 = 0;
  }
  else if (*(int *)(param_1 + 0x40) == 0) {
    if (*(int *)(param_1 + 0x74) == 0) {
      uVar3 = puVar2[8] * *(int *)(param_1 + 0x24) * *(int *)(param_1 + 0x28);
      if (uVar3 < (uint)puVar2[0xb] || uVar3 - puVar2[0xb] == 0) {
        iVar4 = *(int *)(param_1 + 0x3c);
        if (iVar4 == 0x20) {
          if (*(int *)(param_1 + 0x68) != 0x18) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x6c) != 8) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x70) != 0) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x44) != 0x10) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x48) != 8) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x4c) != 0) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x50) != 8) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x54) != 8) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x58) != 0) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x5c) != 0) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x60) != 8) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 100) != 0) {
            return 0xffffffea;
          }
          iVar4 = 8;
          iVar6 = 0;
        }
        else if (iVar4 == 0x10) {
          if (*(int *)(param_1 + 0x6c) != 0) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x44) == 0) {
            if (*(int *)(param_1 + 0x48) != 5) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x4c) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x50) != 5) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x54) != 6) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x58) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x5c) != 0xb) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x60) != 5) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 100) != 0) {
              return 0xffffffea;
            }
            iVar4 = 7;
            iVar6 = 5;
          }
          else {
            if (*(int *)(param_1 + 0x44) != 0xb) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x48) != 5) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x4c) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x50) != 5) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x54) != 6) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x58) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x5c) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x60) != 5) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 100) != 0) {
              return 0xffffffea;
            }
            iVar4 = 7;
            iVar6 = 0;
          }
        }
        else {
          if (iVar4 != 0x18) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x6c) != 0) {
            return 0xffffffea;
          }
          if (*(int *)(param_1 + 0x44) == 0) {
            if (*(int *)(param_1 + 0x48) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x4c) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x50) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x54) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x58) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x5c) != 0x10) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x60) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 100) != 0) {
              return 0xffffffea;
            }
            iVar4 = 9;
            iVar6 = 5;
          }
          else {
            if (*(int *)(param_1 + 0x44) != 0x10) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x48) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x4c) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x50) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x54) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x58) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x5c) != 0) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 0x60) != 8) {
              return 0xffffffea;
            }
            if (*(int *)(param_1 + 100) != 0) {
              return 0xffffffea;
            }
            iVar4 = 9;
            iVar6 = 0;
          }
        }
        uStack_a4 = *puVar2;
        iVar1 = ark_disp_get_layer_cfg();
        if (iVar1 == 0) {
          uVar5 = 0;
          if (((iStack_88 != iVar4) || (iStack_20 != iVar6)) ||
             ((iStack_84 != *(int *)(param_1 + 0x24) || (iStack_80 != *(int *)(param_1 + 0x28))))) {
            uStack_a0 = 1;
            iStack_84 = *(undefined4 *)(param_1 + 0x24);
            iStack_80 = *(undefined4 *)(param_1 + 0x28);
            disableIRQinterrupts();
            iStack_88 = iVar4;
            iStack_20 = iVar6;
            iVar4 = ark_disp_try_layer_cfg(&uStack_a4);
            if (iVar4 == 0) {
              disableIRQinterrupts();
              iVar4 = ark_disp_set_layer_cfg(&uStack_a4);
              if (iVar4 != 0) {
                uVar5 = 0xffffffea;
              }
            }
            else {
              uVar5 = 0xffffffea;
            }
          }
        }
        else {
          uVar5 = 0xffffffea;
        }
      }
      else {
        uVar5 = 0xffffffea;
      }
    }
    else {
      uVar5 = 0xffffffea;
    }
  }
  else {
    uVar5 = 0xffffffea;
  }
  return uVar5;
}


```

## Function: `ark_disp_sync_other_cfg_to_fb_info` (@ 802e2f84)

```c

undefined4 ark_disp_sync_other_cfg_to_fb_info(int param_1,int param_2)

{
  int iVar1;
  int iVar2;
  
  iVar1 = param_2;
  if ((param_2 == 0) && (iVar1 = iRam805fd0c0, iRam805fd0c0 == 0)) {
    return 0xffffffea;
  }
  iRam805fd0c0 = iVar1;
  iVar1 = iRam805fd0c0;
  iVar2 = param_1 * 0x51c + iRam805fd0c0;
  *(undefined4 *)(iVar2 + 0x298) = *(undefined4 *)(iVar2 + 0x110);
  *(uint *)(iVar2 + 0x29c) =
       (uint)(*(int *)(iVar2 + 0x68) *
             *(int *)(iVar2 + 0x180) * *(int *)(iVar2 + 0x128) * *(int *)(iVar2 + 300)) >> 3;
  *(short *)(iVar2 + 0x2ae) = (short)*(undefined4 *)(iVar2 + 300);
  *(undefined2 *)(iVar2 + 0x2b0) = 0;
  *(undefined4 *)(iVar2 + 0x2b4) = *(undefined4 *)(iVar2 + 0x150);
  *(undefined4 *)(iVar2 + 0x3f4) = *(undefined4 *)(iVar2 + 0x10c);
  if (((*(int *)(iVar2 + 0x1e8) != *(int *)(iVar2 + 0x128)) ||
      (iVar2 = param_1 * 0x51c + iVar1, *(int *)(iVar2 + 0x1ec) != *(int *)(iVar2 + 300))) ||
     (iVar2 = param_1 * 0x51c + iVar1, *(int *)(iVar2 + 0x200) != *(int *)(iVar2 + 0x180))) {
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x1f8) = 0;
    *(undefined4 *)(iVar2 + 0x1fc) = 0;
  }
  iVar2 = param_1 * 0x51c + iVar1;
  *(undefined4 *)(iVar2 + 0x1e8) = *(undefined4 *)(iVar2 + 0x128);
  *(undefined4 *)(iVar2 + 0x1ec) = *(undefined4 *)(iVar2 + 300);
  *(undefined4 *)(iVar2 + 0x1f0) = *(undefined4 *)(iVar2 + 0x128);
  *(int *)(iVar2 + 500) = *(int *)(iVar2 + 300) * *(int *)(iVar2 + 0x68);
  *(undefined4 *)(iVar2 + 0x200) = *(undefined4 *)(iVar2 + 0x180);
  *(undefined4 *)(iVar2 + 0x204) = 0;
  *(undefined4 *)(iVar2 + 0x238) = 0;
  switch(*(undefined4 *)(iVar2 + 0x124)) {
  case 6:
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x22c) = 0;
    *(undefined4 *)(iVar2 + 0x230) = 0;
    *(undefined4 *)(iVar2 + 0x234) = 0;
    *(undefined4 *)(iVar2 + 0x208) = 0;
    *(undefined4 *)(iVar2 + 0x20c) = 5;
    *(undefined4 *)(iVar2 + 0x210) = 0;
    *(undefined4 *)(iVar2 + 0x214) = 5;
    *(undefined4 *)(iVar2 + 0x218) = 5;
    *(undefined4 *)(iVar2 + 0x21c) = 0;
    *(undefined4 *)(iVar2 + 0x220) = 10;
    *(undefined4 *)(iVar2 + 0x224) = 5;
    *(undefined4 *)(iVar2 + 0x228) = 0;
    break;
  case 7:
    switch(*(undefined4 *)(param_1 * 0x51c + iVar1 + 0x174)) {
    case 0:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0xb;
      *(undefined4 *)(iVar2 + 0x20c) = 5;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 5;
      *(undefined4 *)(iVar2 + 0x218) = 6;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0;
      *(undefined4 *)(iVar2 + 0x224) = 5;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 1:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0xb;
      *(undefined4 *)(iVar2 + 0x20c) = 5;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0;
      *(undefined4 *)(iVar2 + 0x218) = 6;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 6;
      *(undefined4 *)(iVar2 + 0x224) = 5;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 2:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 5;
      *(undefined4 *)(iVar2 + 0x20c) = 5;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 10;
      *(undefined4 *)(iVar2 + 0x218) = 6;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0;
      *(undefined4 *)(iVar2 + 0x224) = 5;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 3:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0;
      *(undefined4 *)(iVar2 + 0x20c) = 5;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 10;
      *(undefined4 *)(iVar2 + 0x218) = 6;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 5;
      *(undefined4 *)(iVar2 + 0x224) = 5;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 4:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 6;
      *(undefined4 *)(iVar2 + 0x20c) = 5;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0;
      *(undefined4 *)(iVar2 + 0x218) = 6;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0xb;
      *(undefined4 *)(iVar2 + 0x224) = 5;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    default:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0;
      *(undefined4 *)(iVar2 + 0x20c) = 5;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 5;
      *(undefined4 *)(iVar2 + 0x218) = 6;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0xb;
      *(undefined4 *)(iVar2 + 0x224) = 5;
      *(undefined4 *)(iVar2 + 0x228) = 0;
    }
    break;
  case 8:
    switch(*(undefined4 *)(param_1 * 0x51c + iVar1 + 0x174)) {
    case 0:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0x18;
      *(undefined4 *)(iVar2 + 0x230) = 8;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0x10;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 8;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 1:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0x18;
      *(undefined4 *)(iVar2 + 0x230) = 8;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0x10;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 8;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 2:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0x18;
      *(undefined4 *)(iVar2 + 0x230) = 8;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 8;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0x10;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 3:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0x18;
      *(undefined4 *)(iVar2 + 0x230) = 8;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0x10;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 8;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 4:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0x18;
      *(undefined4 *)(iVar2 + 0x230) = 8;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 8;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0x10;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    default:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0x18;
      *(undefined4 *)(iVar2 + 0x230) = 8;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 8;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0x10;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
    }
    break;
  case 9:
    switch(*(undefined4 *)(param_1 * 0x51c + iVar1 + 0x174)) {
    case 0:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0x10;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 8;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 1:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0x10;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 8;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 2:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 8;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0x10;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 3:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0x10;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 8;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    case 4:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 8;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 0;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0x10;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
      break;
    default:
      iVar2 = param_1 * 0x51c + iVar1;
      *(undefined4 *)(iVar2 + 0x22c) = 0;
      *(undefined4 *)(iVar2 + 0x230) = 0;
      *(undefined4 *)(iVar2 + 0x234) = 0;
      *(undefined4 *)(iVar2 + 0x208) = 0;
      *(undefined4 *)(iVar2 + 0x20c) = 8;
      *(undefined4 *)(iVar2 + 0x210) = 0;
      *(undefined4 *)(iVar2 + 0x214) = 8;
      *(undefined4 *)(iVar2 + 0x218) = 8;
      *(undefined4 *)(iVar2 + 0x21c) = 0;
      *(undefined4 *)(iVar2 + 0x220) = 0x10;
      *(undefined4 *)(iVar2 + 0x224) = 8;
      *(undefined4 *)(iVar2 + 0x228) = 0;
    }
    break;
  case 10:
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x22c) = 0;
    *(undefined4 *)(iVar2 + 0x230) = 1;
    *(undefined4 *)(iVar2 + 0x234) = 0;
    *(undefined4 *)(iVar2 + 0x208) = 1;
    *(undefined4 *)(iVar2 + 0x20c) = 5;
    *(undefined4 *)(iVar2 + 0x210) = 0;
    *(undefined4 *)(iVar2 + 0x214) = 6;
    *(undefined4 *)(iVar2 + 0x218) = 5;
    *(undefined4 *)(iVar2 + 0x21c) = 0;
    *(undefined4 *)(iVar2 + 0x220) = 0xb;
    *(undefined4 *)(iVar2 + 0x224) = 5;
    *(undefined4 *)(iVar2 + 0x228) = 0;
    break;
  case 0xb:
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x22c) = 0;
    *(undefined4 *)(iVar2 + 0x230) = 1;
    *(undefined4 *)(iVar2 + 0x234) = 0;
    *(undefined4 *)(iVar2 + 0x208) = 1;
    *(undefined4 *)(iVar2 + 0x20c) = 8;
    *(undefined4 *)(iVar2 + 0x210) = 0;
    *(undefined4 *)(iVar2 + 0x214) = 9;
    *(undefined4 *)(iVar2 + 0x218) = 8;
    *(undefined4 *)(iVar2 + 0x21c) = 0;
    *(undefined4 *)(iVar2 + 0x220) = 0x11;
    *(undefined4 *)(iVar2 + 0x224) = 8;
    *(undefined4 *)(iVar2 + 0x228) = 0;
    break;
  case 0xc:
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x22c) = 0;
    *(undefined4 *)(iVar2 + 0x230) = 4;
    *(undefined4 *)(iVar2 + 0x234) = 0;
    *(undefined4 *)(iVar2 + 0x208) = 4;
    *(undefined4 *)(iVar2 + 0x20c) = 8;
    *(undefined4 *)(iVar2 + 0x210) = 0;
    *(undefined4 *)(iVar2 + 0x214) = 0xc;
    *(undefined4 *)(iVar2 + 0x218) = 8;
    *(undefined4 *)(iVar2 + 0x21c) = 0;
    *(undefined4 *)(iVar2 + 0x220) = 0x14;
    *(undefined4 *)(iVar2 + 0x224) = 8;
    *(undefined4 *)(iVar2 + 0x228) = 0;
    break;
  case 0xd:
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x22c) = 0;
    *(undefined4 *)(iVar2 + 0x230) = 0;
    *(undefined4 *)(iVar2 + 0x234) = 0;
    *(undefined4 *)(iVar2 + 0x208) = 0;
    *(undefined4 *)(iVar2 + 0x20c) = 6;
    *(undefined4 *)(iVar2 + 0x210) = 0;
    *(undefined4 *)(iVar2 + 0x214) = 6;
    *(undefined4 *)(iVar2 + 0x218) = 6;
    *(undefined4 *)(iVar2 + 0x21c) = 0;
    *(undefined4 *)(iVar2 + 0x220) = 0xc;
    *(undefined4 *)(iVar2 + 0x224) = 6;
    *(undefined4 *)(iVar2 + 0x228) = 0;
    break;
  case 0xe:
    iVar2 = param_1 * 0x51c + iVar1;
    *(undefined4 *)(iVar2 + 0x22c) = 0;
    *(undefined4 *)(iVar2 + 0x230) = 1;
    *(undefined4 *)(iVar2 + 0x234) = 0;
    *(undefined4 *)(iVar2 + 0x208) = 1;
    *(undefined4 *)(iVar2 + 0x20c) = 6;
    *(undefined4 *)(iVar2 + 0x210) = 0;
    *(undefined4 *)(iVar2 + 0x214) = 7;
    *(undefined4 *)(iVar2 + 0x218) = 6;
    *(undefined4 *)(iVar2 + 0x21c) = 0;
    *(undefined4 *)(iVar2 + 0x220) = 0xd;
    *(undefined4 *)(iVar2 + 0x224) = 6;
    *(undefined4 *)(iVar2 + 0x228) = 0;
    break;
  default:
    *(undefined4 *)(param_1 * 0x51c + iVar1 + 0x238) = 1;
  }
  iVar1 = param_1 * 0x51c + iVar1;
  *(undefined4 *)(iVar1 + 0x240) = *(undefined4 *)(iVar1 + 0x134);
  *(undefined4 *)(iVar1 + 0x244) = *(undefined4 *)(iVar1 + 0x130);
  return 0;
}


```

## Function: `ark_disp_fb_init` (@ 802e3940)

```c

undefined4 ark_disp_fb_init(int param_1)

{
  undefined2 uVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  int iVar5;
  int iVar6;
  int iVar7;
  undefined1 auStack_38 [20];
  
  iVar5 = param_1 + 0x48;
  iVar7 = 0;
  iRam805fd0c0 = param_1;
  do {
    if (iVar7 == 0 && 1 < uRam805eeed4) {
      iVar6 = param_1 + 0xfb8;
      iVar4 = param_1 + 0x106c;
      iVar3 = param_1 + 0x10d8;
    }
    else if (iVar7 == 3 && 1 < uRam805eeed4) {
      iVar3 = param_1 + 0x184;
      iVar6 = param_1 + 100;
      iVar4 = param_1 + 0x118;
    }
    else {
      iVar3 = iVar5 + 0x13c;
      iVar6 = iVar5 + 0x1c;
      iVar4 = iVar5 + 0xd0;
    }
    *(undefined4 *)(iVar3 + 0x44) = 0xffffffff;
    *(undefined4 *)(iVar3 + 0x48) = 0;
    sprintf(auStack_38,&UNK_805304d8,iVar7);
    strcpy(iVar3 + 0x104,auStack_38);
    *(undefined4 *)(iVar3 + 0x114) = *(undefined4 *)(iVar6 + 0xac);
    if (iVar7 == 0) {
      iVar2 = 0x800000;
    }
    else {
      iVar2 = *(int *)(iVar6 + 0xc) * *(int *)(iVar6 + 4);
    }
    *(int *)(iVar3 + 0x118) = iVar2;
    *(undefined4 *)(iVar3 + 0x11c) = 0;
    *(undefined4 *)(iVar3 + 0x120) = 0;
    *(undefined4 *)(iVar3 + 0x124) = 2;
    *(undefined2 *)(iVar3 + 0x128) = 0;
    if (*(int *)(iVar6 + 4) == 0) {
      uVar1 = 0;
    }
    else {
      uVar1 = (undefined2)*(undefined4 *)(iVar4 + 0x14);
    }
    *(undefined2 *)(iVar3 + 0x12a) = uVar1;
    *(undefined2 *)(iVar3 + 300) = 0;
    *(undefined4 *)(iVar3 + 0x130) = *(undefined4 *)(iVar4 + 0x38);
    *(undefined4 *)(iVar3 + 0x134) = 0xe0500000;
    *(undefined4 *)(iVar3 + 0x138) = 0x800;
    *(undefined4 *)(iVar3 + 0x13c) = 0;
    *(undefined4 *)(iVar3 + 0x270) = *(undefined4 *)(iVar6 + 0xa8);
    *(undefined4 *)(iVar3 + 0x274) = 0;
    *(undefined **)(iVar3 + 0x260) = &UNK_805e67e8;
    *(int *)(iVar3 + 0x278) = iVar3;
    *(int *)(iVar3 + 0x284) = iVar5;
    *(undefined4 *)(iVar3 + 100) = *(undefined4 *)(iVar4 + 0x10);
    *(undefined4 *)(iVar3 + 0x68) = *(undefined4 *)(iVar4 + 0x14);
    *(undefined4 *)(iVar3 + 0x6c) = *(undefined4 *)(iVar4 + 0x10);
    *(int *)(iVar3 + 0x70) = *(int *)(iVar4 + 0x14) * *(int *)(iVar6 + 4);
    *(undefined4 *)(iVar3 + 0x74) = 0;
    *(undefined4 *)(iVar3 + 0x78) = 0;
    *(undefined4 *)(iVar3 + 0x7c) = *(undefined4 *)(iVar4 + 0x68);
    *(undefined4 *)(iVar3 + 0x80) = 0;
    *(undefined4 *)(iVar3 + 0xa8) = 0x18;
    *(undefined4 *)(iVar3 + 0xac) = 8;
    *(undefined4 *)(iVar3 + 0xb0) = 0;
    *(undefined4 *)(iVar3 + 0x84) = 0x10;
    *(undefined4 *)(iVar3 + 0x88) = 8;
    *(undefined4 *)(iVar3 + 0x8c) = 0;
    *(undefined4 *)(iVar3 + 0x90) = 8;
    *(undefined4 *)(iVar3 + 0x94) = 8;
    *(undefined4 *)(iVar3 + 0x98) = 0;
    *(undefined4 *)(iVar3 + 0x9c) = 0;
    *(undefined4 *)(iVar3 + 0xa0) = 8;
    *(undefined4 *)(iVar3 + 0xa4) = 0;
    *(undefined4 *)(iVar3 + 0xb4) = 0;
    *(undefined4 *)(iVar3 + 0xb8) = 0;
    *(undefined4 *)(iVar3 + 0xbc) = *(undefined4 *)(iVar4 + 0x1c);
    *(undefined4 *)(iVar3 + 0xc0) = *(undefined4 *)(iVar4 + 0x18);
    *(undefined4 *)(iVar3 + 0xc4) = 0;
    *(undefined4 *)(iVar3 + 0xe8) = 0;
    iVar4 = fb_alloc_cmap(iVar3 + 0x23c,0x100);
    if (iVar4 < 0) {
      if (-1 < iVar7) {
        param_1 = iVar7 * 0x51c + param_1;
        do {
          iVar7 = iVar7 + -1;
          __arm_iounmap(*(undefined4 *)(param_1 + 0x3f4));
          param_1 = param_1 + -0x51c;
        } while (iVar7 != -1);
        return 0xffffffea;
      }
      return 0xffffffea;
    }
    iVar4 = register_framebuffer(iVar3 + 0x40);
    if (iVar4 < 0) {
      __arm_iounmap(*(undefined4 *)(iVar3 + 0x270));
      if (-1 < iVar7) {
        iVar5 = iVar7 * 0x51c + param_1 + 0x3c0;
        do {
          __arm_iounmap(*(undefined4 *)(iVar5 + 0x34));
          fb_dealloc_cmap(iVar5);
          iVar7 = iVar7 + -1;
          iVar5 = iVar5 + -0x51c;
        } while (iVar7 != -1);
        return 0xffffffea;
      }
      return 0xffffffea;
    }
    iVar7 = iVar7 + 1;
    iVar5 = iVar5 + 0x51c;
  } while (iVar7 != 5);
  return 0;
}


```

## Function: `ark_disp_probe` (@ 80416820)

```c

uint ark_disp_probe(undefined4 param_1)

{
  uint uVar1;
  
  uRam805fd08c = param_1;
  uVar1 = __disp_probe();
  if (uVar1 < 0xfffff001) {
    uVar1 = 0;
  }
  return uVar1;
}


```

## Function: `ark_disp_remove` (@ 8041774c)

```c

undefined4 ark_disp_remove(int param_1)

{
  int iVar1;
  
  iVar1 = dev_get_drvdata(param_1 + 8);
  if (iVar1 != 0) {
    if (-1 < *(int *)(iVar1 + 0x38)) {
      free_irq(*(int *)(iVar1 + 0x38),iVar1);
      *(undefined4 *)(iVar1 + 0x38) = 0xffffffff;
    }
    if (-1 < *(int *)(iVar1 + 0x3c)) {
      free_irq(*(int *)(iVar1 + 0x3c),iVar1);
      *(undefined4 *)(iVar1 + 0x3c) = 0xffffffff;
    }
    remove_proc_entry(&UNK_804e1140,0);
    misc_deregister(iVar1 + 4);
    kfree(iVar1);
    return 0;
  }
  return 0xffffffed;
}


```

## Function: `evdev_init` (@ 805abda4)

```c

void evdev_init(void)

{
  input_register_handler(&UNK_805e5818);
  return;
}


```

## Function: `ark_disp_init` (@ 805ac134)

```c

int ark_disp_init(void)

{
  int iVar1;
  
  iVar1 = platform_driver_register(&UNK_805e6048);
  if (iVar1 != 0) {
    printk(&UNK_8052ceb4,&__func___24937,0x801);
  }
  return iVar1;
}


```

## Function: `screen_id_setup` (@ 805ac16c)

```c

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void screen_id_setup(void)

{
  undefined4 in_r3;
  
  uRam805fd094 = 8;
  memcpy(_UNK_805ac198,0x805eecd0,0x78,0x805fd094,in_r3);
  return;
}


```

