/* config.h – Unified configuration for libmodbus 3.2.0
 * Works on Windows (MinGW / MSVC) and Linux (glibc / musl). */

#ifndef LIBMODBUS_CONFIG_H
#define LIBMODBUS_CONFIG_H

/* ---- Common to both platforms ---------------------------------------- */
#define HAVE_ARPA_INET_H        1   /* Windows will skip this via #ifdef */
#define HAVE_ERRNO_H            1
#define HAVE_FCNTL_H            1
#define HAVE_LIMITS_H           1
#define HAVE_NETDB_H            1
#define HAVE_NETINET_IN_H       1
#define HAVE_NETINET_IP_H       1
#define HAVE_NETINET_TCP_H      1
#define HAVE_SYS_IOCTL_H        1   /* On Windows, ioctl.h is absent but
                                       the library guards its use. */
#define HAVE_SYS_TIME_H         1
#define HAVE_SYS_TYPES_H        1
#define HAVE_TERMIOS_H          1   /* On Windows, termios.h is absent but
                                       the library guards its use. */
#define HAVE_TIME_H             1
#define HAVE_UNISTD_H           1

#define HAVE_GETADDRINFO        1
#define HAVE_GETTIMEOFDAY       1
#define HAVE_INET_NTOP          1
#define HAVE_INET_PTON          1
#define HAVE_SELECT             1
#define HAVE_SOCKET             1
#define HAVE_STRERROR           1

/* strlcpy is built‑in on some Linux libcs and on modern glibc.
 * On Windows it is never present.  Setting it to 0 makes libmodbus
 * provide its own implementation, which is safe on all platforms. */
#define HAVE_STRLCPY            0

/* ---- Windows‑specific ------------------------------------------------ */
#ifdef _WIN32

#  define HAVE_WINSOCK2_H       1
#  define HAVE_DECL_TIOCSRS485  0   /* No RS‑485 ioctl on Windows */
#  define HAVE_DECL_TIOCM_RTS   0
#  define HAVE_STRUCT_TERMIOS2  0
#  define HAVE_LINUX_SERIAL_H   0

/* Required for MinGW with GCC 4.8.1 and for inet_pton */
#  define WINVER                0x0501
#  ifndef _WIN32_WINNT
#    define _WIN32_WINNT        0x0600
#  endif

/* ---- Linux / POSIX‑specific ----------------------------------------- */
#else  /* !_WIN32 */

#  define HAVE_WINSOCK2_H       0
#  define HAVE_DECL_TIOCSRS485  1   /* Enable RS‑485 kernel support   */
#  define HAVE_DECL_TIOCM_RTS   1   /* Enable manual RTS toggling     */
#  define HAVE_STRUCT_TERMIOS2  1   /* Linux termios2 (if available)  */
#  define HAVE_LINUX_SERIAL_H   1

#endif /* _WIN32 */

#endif /* LIBMODBUS_CONFIG_H */