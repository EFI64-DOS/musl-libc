prepare_source(musl-libc kraj/musl 77eea77896d23fe8fb8455c5057d349267974a4f src/process/waitpid.c)
configure_file(upstream/src/internal/syscall_ret.c syscall_ret.c COPYONLY)
# Single-threaded, freestanding libc profile for early userspace.
add_library(musl-init OBJECT src/edos.c
    "${CMAKE_CURRENT_BINARY_DIR}/syscall_ret.c"
    upstream/src/process/execve.c upstream/src/process/waitpid.c
    upstream/src/unistd/getpid.c upstream/src/unistd/getuid.c
    upstream/src/unistd/chdir.c upstream/src/unistd/setpgid.c
    upstream/src/unistd/sleep.c upstream/src/unistd/write.c
    upstream/src/unistd/read.c upstream/src/unistd/_exit.c
    upstream/src/signal/kill.c
    upstream/src/string/strlen.c upstream/src/string/strcmp.c
    upstream/src/string/strncmp.c upstream/src/string/memset.c
    upstream/src/string/memcpy.c)
target_include_directories(musl-init PUBLIC include)
configure_file(port/edos_syscall.h edos_syscall.h COPYONLY)
target_include_directories(musl-init PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_options(musl-init PUBLIC ${COMMON_CFLAGS} -O2 -U_WIN32 -U_WIN64 -fno-builtin -nostdlibinc)
target_link_options(musl-init INTERFACE -nostdlib)

set(gen "${CMAKE_CURRENT_BINARY_DIR}/edos")
file(GLOB_RECURSE port_inputs CONFIGURE_DEPENDS port/* internal/*)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS prepare.py arena.patch ${port_inputs})
execute_process(COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/prepare.py" "${gen}" COMMAND_ERROR_IS_FATAL ANY)
foreach(header desktop_preferences.h driver.h linux/fb.h drm/drm.h)
    configure_file("../shared/include/${header}" "${gen}/include/${header}" COPYONLY)
endforeach()
include("${gen}/sources.cmake")
add_library(efi64dos_musl STATIC ${musl_sources} "${gen}/fenv.S" runtime/crt0.S runtime/native.c runtime/pty.c
    upstream/src/termios/tcgetattr.c upstream/src/termios/tcsetattr.c upstream/src/termios/cfmakeraw.c
    runtime/pthread.c runtime/cpu.c runtime/sync.c runtime/https.c runtime/compat.c runtime/xattr.c runtime/uname.c runtime/fcntl.c runtime/paths.c runtime/sigaction.c runtime/framebuffer.c runtime/display.c)
add_library(EFI64DOS::runtime ALIAS efi64dos_musl)
set_target_properties(efi64dos_musl PROPERTIES EXPORT_NAME runtime)
target_include_directories(efi64dos_musl PRIVATE internal "${gen}/internal"
    PUBLIC "$<BUILD_INTERFACE:${gen}/include>" "$<INSTALL_INTERFACE:include>")
target_compile_options(efi64dos_musl PUBLIC ${COMMON_CFLAGS} -U_WIN32 -U_WIN64 -nostdlibinc $<$<COMPILE_LANG_AND_ID:C,Clang>:-femulated-tls> $<$<COMPILE_LANG_AND_ID:CXX,Clang>:-femulated-tls>
    PRIVATE -O2 -Wno-macro-redefined -Wno-shift-op-parentheses -fno-builtin "$<$<COMPILE_LANGUAGE:C>:-include>" "$<$<COMPILE_LANGUAGE:C>:port.h>")
target_compile_definitions(efi64dos_musl PUBLIC __EFI64DOS__=1 __EDOS__=1)
set(is_app "$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>")
target_sources(efi64dos_musl INTERFACE
    "$<BUILD_INTERFACE:$<${is_app}:${CMAKE_CURRENT_SOURCE_DIR}/runtime/syscalls.c>>"
    "$<INSTALL_INTERFACE:$<${is_app}:$<INSTALL_PREFIX>/share/efi64dos/syscalls.c>>")
set_property(TARGET efi64dos_musl APPEND PROPERTY INTERFACE_LINK_DEPENDS
    "$<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/tinycc/edos-tcc>"
    "$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/bin/edos-tcc>")
install(TARGETS efi64dos_musl EXPORT efi64dosTargets ARCHIVE DESTINATION lib)
install(DIRECTORY "${gen}/include/" DESTINATION include)
install(FILES runtime/syscalls.c DESTINATION share/efi64dos)
install(FILES COPYRIGHT DESTINATION share/doc/efi64dos/musl)
