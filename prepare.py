# SPDX-License-Identifier: MIT
"""Build an LLP64 EDOS sysroot and private sources without editing upstream."""
from pathlib import Path
import subprocess, sys, re
root=Path(__file__).resolve().parent
src=root/'upstream'
out=Path(sys.argv[1])
inc=out/'include'
pending={}
def write(p,s):
    p.parent.mkdir(parents=True,exist_ok=True)
    pending[p]=s
def edit(p,*pairs):
    s=pending[p]
    for a,b in pairs:
        assert a in s,a
        s=s.replace(a,b)
    write(p,s)
for base,where in [(src/'include',inc),(src/'arch/generic/bits',inc/'bits'),(src/'arch/x86_64/bits',inc/'bits'),(root/'port',inc)]:
    for p in base.rglob('*.h'):write(where/p.relative_to(base),p.read_text())
write(inc/'bits/float.h',(src/'arch/arm/bits/float.h').read_text())
types=subprocess.check_output(['sed','-f','tools/mkalltypes.sed','arch/x86_64/bits/alltypes.h.in','include/alltypes.h.in'],cwd=src,text=True)
types=types.replace(' long\n',' long long\n').replace('0x7fffffffffffffffL','0x7fffffffL').replace('int wchar_t','unsigned short wchar_t').replace('struct __sigset_t { unsigned long __bits[128/sizeof(long)]; }','unsigned int')
types=types.replace("typedef unsigned long pthread_t;", "typedef unsigned long long pthread_t;")
types=types.replace("unsigned long __s[sizeof(long)==8?7:9]", "size_t __s[7]")
# Avoid depending on size_t having already been requested by the includer.
types=types.replace("size_t __s[7]", "unsigned long long __s[7]")
write(inc/'bits/alltypes.h',types)
edit(inc/'bits/stdint.h',('#if __LONG_MAX == 0x7fffffffL','#if 0'))
edit(inc/'stdint.h',('#if UINTPTR_MAX == UINT64_MAX','#if __LONG_MAX > 0x7fffffffL'))
edit(inc/'inttypes.h',('__PRI64  "l"','__PRI64  "ll"'),('__PRIPTR "l"','__PRIPTR "ll"'))
edit(inc/'limits.h',('SSIZE_MAX LONG_MAX','SSIZE_MAX LLONG_MAX'))
for header in ('stdint.h','wchar.h'):
    path=inc/header
    write(path,re.sub(r"#if L'\\0'-1 > 0.*?#endif", "#define WCHAR_MAX 65535\n#define WCHAR_MIN 0",pending[path],flags=re.S))
write(inc/'bits/syscall.h','#include <edos_syscall.h>\n')
edit(inc/'fcntl.h',('F_DUPFD_CLOEXEC 1030','F_DUPFD_CLOEXEC 14'))
edit(inc/'endian.h',('__bswap32(__x)+0ULL<<32','(__bswap32(__x)+0ULL)<<32'))
edit(inc/'math.h',('#if 100*__GNUC__+__GNUC_MINOR__ >= 303','#if defined(__clang__) || 100*__GNUC__+__GNUC_MINOR__ >= 303'))
edit(inc/'time.h',('CLOCK_REALTIME           0','CLOCK_REALTIME           1'),('CLOCK_MONOTONIC          1','CLOCK_MONOTONIC          4'))
edit(inc/'signal.h',('SIG_BLOCK     0','SIG_BLOCK     1'),('SIG_UNBLOCK   1','SIG_UNBLOCK   2'),('SIG_SETMASK   2','SIG_SETMASK   0'))
sig=inc/'bits/signal.h'
write(sig,pending[sig].split('#define SIGHUP')[0]+(root/'port/signals.def').read_text()+'\n#define _NSIG 32\n')
write(inc/'features.h','#ifndef _GNU_SOURCE\n#define _GNU_SOURCE 1\n#endif\n'+(src/'include/features.h').read_text())
# Native COFF linker has no ELF weak aliases. Keep real aliases, discard
# optional fallback definitions supplied by other archive members.
for p in (src/'src/internal').glob('*.h'):
    if not (root/'internal'/p.name).exists():write(out/'internal'/p.name,p.read_text())
write(out/'internal/fp_arch.h',(src/'arch/generic/fp_arch.h').read_text())
files=[]
groups={
 'thread':'pthread_attr_destroy pthread_attr_get pthread_attr_setdetachstate pthread_attr_setguardsize pthread_attr_setinheritsched pthread_attr_setschedparam pthread_attr_setschedpolicy pthread_attr_setscope pthread_attr_setstack pthread_attr_setstacksize pthread_barrierattr_destroy pthread_barrierattr_init pthread_barrierattr_setpshared pthread_condattr_destroy pthread_condattr_setpshared pthread_mutexattr_destroy pthread_mutexattr_init pthread_mutexattr_setpshared pthread_mutexattr_settype pthread_rwlockattr_destroy pthread_rwlockattr_init pthread_rwlockattr_setpshared',
'fenv':'__flt_rounds fegetexceptflag feholdexcept fesetexceptflag fesetround feupdateenv',
'stdio':'''__fdopen __fmodeflags __overflow __stdio_read __stdio_write __stdio_seek __stdout_write __toread __towrite __uflow asprintf ext clearerr fclose feof ferror fflush fgetc getwc putwc fgetwc fputwc ungetwc fwide fgetpos fgets fileno fopen fprintf fputc fputs fread fscanf fseek fsetpos ftell fwrite getc getchar getdelim getline ofl ofl_add perror printf rewind putc putchar puts scanf setbuf setvbuf snprintf sprintf sscanf stdin stdout stderr ungetc vasprintf vfprintf vfscanf vprintf vscanf vsnprintf vsprintf vsscanf vdprintf dprintf tmpnam''',
'stdlib':'abs atoi atol atoll atof bsearch div labs llabs ldiv lldiv qsort qsort_nr strtod strtol wcstod wcstol',
'internal':'floatscan intscan shgetc',
'string':'*','math':'*','ctype':'*','multibyte':'*',
'regex':'fnmatch regcomp regexec regerror tre-mem',
'prng':'rand rand_r random',
'env':'getenv setenv putenv unsetenv',
'unistd':'sleep',
'time':'__month_to_secs __secs_to_tm __tm_to_secs __year_to_secs asctime asctime_r ctime difftime gmtime gmtime_r time timegm strftime wcsftime',
'malloc/oldmalloc':'malloc aligned_alloc',
'errno':'strerror',
'locale':'localeconv langinfo strcoll wcscoll strxfrm wcsxfrm',
'misc':'getopt getopt_long realpath',
'network':'proto',
'passwd':'getpwent getpwent_a fgetpwent getpw_a getpw_r getgrent getgrent_a fgetgrent getgr_a getgr_r',
'temp':'__randname',
'malloc':'posix_memalign',
}
for group,names in groups.items():
    d=src/'src'/group
    for p in (sorted(d.glob('*.c')) if names=='*' else [d/(n+'.c') for n in names.split()]):
        if p.stem in ['strsignal','strerror_l','iconv','__invtrigl']: continue
        s=p.read_text()
        s=re.sub(r'weak_alias\(dummy\w*, (?:__std\w+_used|__.*_l|__stdio_exit_needed)\);','',s)
        # EDOS uses one UTF-8 locale for all streams and threads.
        if p.stem in ('fgetwc','fputwc','ungetwc'):
            s=re.sub(r'(?m)^\s*(?:locale_t \*ploc = .*|\*ploc = .*);$', '', s)
        if p.stem=='fwide':
            s=s.replace('UTF8_LOCALE','C_LOCALE')
        if p.stem in ('putenv','unsetenv'):
            s=s.replace('weak_alias(dummy, __env_rm_add);','void __env_rm_add(char *,char *);')
        # EDOS wchar_t holds one BMP character. Preserve full UTF-8 scalars
        # through the C11 char32_t and surrogate-pair char16_t interfaces.
        if p.stem in ('mbrtoc32','c32rtomb'):
            fn='mbrtowc' if p.stem=='mbrtoc32' else 'wcrtomb'
            s=(d/(fn+'.c')).read_text().replace('wchar_t','char32_t').replace(fn,p.stem)
            s='#include <uchar.h>\n'+s
        if p.stem in ('mbrtoc16','c16rtomb'):
            s=s.replace('wchar_t wc','char32_t wc').replace('mbrtowc','mbrtoc32').replace('wcrtomb','c32rtomb')
        if p.stem in ('mbrtowc','mbtowc','mbsrtowcs'):
            s=s.replace('SB-SA','0xefU-SA')
        if p.stem=='wcwidth':
            s=s[:s.index('\tif (wc-0x20000U')]+'\treturn 1;\n}\n'
        if p.stem=='vfscanf':
            s=s.replace("case 't':\n\t\t\tsize = SIZE_l;", "case 't':\n\t\t\tsize = SIZE_ll;")
        if p.stem=='regexec':
            pos=s.index('  tre_tnfa_t *tnfa = (void *)preg')
            s=s[:pos]+(root/'internal/startend.inc').read_text()+s[pos:]
        if p.stem in ('getpw_a','getgr_a'):
            # The system databases are local. There is no Linux nscd endpoint.
            s=s[:s.index('#include "nscd.h"')]+s[s.index('int __get'):]
            s=s[:s.index('if (!*res &&')]+s[s.index('done:'):]
        if p.stem=='aligned_alloc':
            # EDOS has a single, non-interposable allocator.
            s=s.replace('(__malloc_replaced && !__aligned_alloc_replaced)', '0')
        if p.stem=='__randname':
            s=s.replace('#include "pthread_impl.h"', '#include <sched.h>').replace('__pthread_self()->tid','gettid()')
        if p.stem=='tmpnam':
            s=s.replace('#include "syscall.h"', 'char *__randname(char *);')
            start=s.index('#ifdef SYS_readlink')
            s=s[:start]+"""        struct stat st;
        r = lstat(s, &st) ? -errno : 0;
""" + s[s.index('\n',s.index('#endif', start)):]
        if p.stem=='malloc':
            s=subprocess.check_output(['patch','-s','-o','-',str(p),str(root/'arena.patch')],text=True)
        dest=out/'src'/group/p.name
        write(dest,s)
        files.append(str(dest))
    for p in d.glob('*.h'):
        if group=='internal' or p.name in ('getc.h','putc.h'):continue
        write(out/'src'/group/p.name,p.read_text().replace('((long)ptr)','((uintptr_t)ptr)').replace('#include "dynlink.h"','#include "lock.h"'))
write(out/'sources.cmake','set(musl_sources\n'+'\n'.join('  "'+f+'"' for f in files)+'\n)\n')
edit(inc/'regex.h',('#define REG_NOTBOL','#define REG_STARTEND 4\n#define REG_NOTBOL'))

# Convert the SysV register convention and red-zone scratch slot to MS x64.
asm=(src/'src/fenv/x86_64/fenv.s').read_text()
asm=re.sub(r'^\.(type|hidden).*\n','',asm,flags=re.M)
write(out/'fenv.S',asm.replace('%edi','%ecx').replace('%rdi','%rcx').replace('%esi','%edx').replace('%rsi','%rdx').replace('-8(%rsp)','8(%rsp)'))
for path,body in pending.items():
    if not path.exists() or path.read_text()!=body:
        path.write_text(body)
