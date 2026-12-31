# SPDX-License-Identifier: MIT
# Private ABI for bundled commands. The startup code stays in each program,
# and all libc state, signal handling and syscall wrappers live in one DSO.
add_library(commands_runtime SHARED syscalls.c crt0.S)
set_target_properties(commands_runtime PROPERTIES OUTPUT_NAME commands1)
target_compile_definitions(commands_runtime PRIVATE EDOS_RUNTIME_LIBRARY)
target_compile_options(commands_runtime PRIVATE -Os)
target_link_libraries(commands_runtime PRIVATE EFI64DOS::runtime)
add_dependencies(commands_runtime host-tcc)
# Pull the libc archive members needed by this command set. Do not fall
# back to a second static libc in the executable for an unresolved symbol.
set(command_api
    __errno_location __fpurge _exit _fltused abort atexit atoi chdir chmod clearerr
    clock_gettime close environ exit fclose fcntl ferror fflush fgets fnmatch
    fopen fprintf fputc fputs free fscanf fstat fwrite getchar getcwd getenv
    geteuid getopt getopt_long getpid isatty isxdigit localtime lseek lstat
    malloc memcmp memchr memcpy memmove memrchr memset mkdir nanosleep open optarg
    optind perror printf putchar puts qsort read realloc rename rmdir setlocale
    snprintf sprintf stat stderr stdout stpcpy strcasecmp strchr strcmp strcpy
    strcspn strdup strerror strftime strlen strncasecmp strncmp strrchr strsep
    strspn strstr strtod strtol strtoul strtoull time toupper ttyname uname
    unlink vfprintf write)
foreach(symbol IN LISTS command_api)
    target_link_options(commands_runtime PRIVATE "SHELL:-u ${symbol}")
endforeach()

add_library(edos_command_runtime INTERFACE)
if(CONFIG_LINK_STATIC)
    target_link_libraries(edos_command_runtime INTERFACE EFI64DOS::runtime)
    return()
endif()
target_include_directories(edos_command_runtime INTERFACE
    "$<TARGET_PROPERTY:efi64dos_musl,INTERFACE_INCLUDE_DIRECTORIES>")
target_compile_definitions(edos_command_runtime INTERFACE
    "$<TARGET_PROPERTY:efi64dos_musl,INTERFACE_COMPILE_DEFINITIONS>" EDOS_ENTRY_ONLY)
target_compile_options(edos_command_runtime INTERFACE
    "$<TARGET_PROPERTY:efi64dos_musl,INTERFACE_COMPILE_OPTIONS>")
target_sources(edos_command_runtime INTERFACE
    "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:${CMAKE_CURRENT_SOURCE_DIR}/crt0.S>")
target_link_options(edos_command_runtime INTERFACE -nostdlib)
target_link_libraries(edos_command_runtime INTERFACE commands_runtime)
