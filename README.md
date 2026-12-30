# musl for EFI64-DOS

The system CMake build produces libefi64dos_musl.a for userland and the
smaller musl-init object target for runit. Both use EDOS syscalls and the
Microsoft x64 calling convention. The kernel retains its own Newlib build.
See COPYRIGHT for upstream notices and [LICENSE.MIT](LICENSE.MIT) for the EDOS SDK runtime and headers.

Build bootdisk and installer-iso from the combined project. Install the
combined SDK and use its toolchain and EFI64DOS::runtime target. Recompile
application objects and static archives together. Both host and guest
TinyCC include the musl headers and archive. No external libc installation
is required to use the SDK.

prepare.py builds the LLP64 headers and selected sources under the build
directory. port supplies the EDOS ABI. internal adapts musl internals to
COFF and the EDOS descriptor API. arena.patch uses musl oldmalloc with the
application's growable sbrk arena, including large allocations. The runtime
directory contains process startup, event and signal handling, syscall
wrappers and framebuffer support. The runit profile uses src and include.

The combined build also produces `libcommands1.dynll` for bundled commands.
The `edos_command_runtime` target keeps the entry point in each executable
and pulls the required musl archive members into one shared library.
Its private ABI is maintained in `runtime/CMakeLists.txt`. Each process
has independent libc state and grows its own heap on demand.

The default SDK profile is static. It includes stdio, allocation,
strings, numeric conversion, math, regular expressions, UTC time and
EDOS process and descriptor services. Use `pthread_create` for kernel-scheduled
threads with protected stacks, separate errno and per-thread keys. The SDK
selects Clang emulated TLS for C and C++. The runtime uses FS for its thread
pointer. Avoid replacing FS or mixing raw clone threads with pthread calls.
Join, detach, deferred cancellation at explicit checks, condition waits and
joins, mutexes, condition variables, barriers, once, spinlocks and reader/writer
locks are supported. Private robust mutexes support owner recovery on pthread exit.
Asynchronous cancellation, priority inheritance and process-shared robust
mutexes are unsupported. On supported xAPIC systems up to 32 logical CPUs
can run user threads in parallel. Use `sched_getaffinity` with `CPU_COUNT`
for the calling thread or `get_nprocs()` for the online total. Affinity
masks must include CPU 0. Kernel service and
fault handling remain on the boot CPU. Other systems use time slicing.
Public musl headers declare additional APIs beyond those built here.

## License

Original EFI64-DOS contributions use [GPL-2.0-only OR GPL-3.0-or-later](LICENSE), subject to the exceptions listed there.
