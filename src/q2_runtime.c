/* SPDX-License-Identifier: GPL-3.0-or-later */
/* glibc's atexit is normally supplied by libc_nonshared.a, absent from
 * the firmware-derived sysroot. Register with the real libc exit list.
 */
extern int __cxa_atexit(void (*)(void *), void *, void *);
extern void *__dso_handle;
int atexit(void (*fn)(void))
{
    return __cxa_atexit((void (*)(void *))fn, 0, __dso_handle);
}
