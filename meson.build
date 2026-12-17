# SPDX-License-Identifier: MPL-2.0
# Copyright (c) 2021-2026 Seagate Technology LLC and/or its Affiliates, All Rights Reserved
project(
    'opensea-transport',
    'c',
    license: 'MPL-2.0',
    version: '10.3.0',
    meson_version: '>=0.56.0',
    default_options: [
        'warning_level=2',
        'b_pie=true',
        'b_staticpic=true',
        'b_ndebug=if-release',
        'default_library=static',
        'b_asneeded=true',
        'b_lundef=true',
    ],
)

c = meson.get_compiler('c')

warning_flags = []
linker_flags = []  #additional linker flags to add per-compiler for hardening.
ssp_support_dep = []  #Solaris/illumos SSP support library, propagated to consumers of this library

if c.get_id().contains('gcc') or c.get_id().contains('clang')
    #TODO: Add -Wcast-align=strict and fix these issues to help ensure better portability
    #NOTE: -Wsign-conversion can be useful while debugging, but there are numerous places this shows up
    #      and it is not useful, so only add it while debugging.
    #NOTE: 4/4/2024 - adding flags from https://best.openssf.org/Compiler-Hardening-Guides/Compiler-Options-Hardening-Guide-for-C-and-C++
    #NOTE: Where the check below succeeds (GCC >=14 on GNU/Linux) we add -fhardened on
    #      top of the explicit flags here; the explicit flags are equal or stronger than
    #      the -fhardened set, so no component is reduced. -fhardened is only supported
    #      on GNU/Linux targets (GCC docs), so Clang, MSVC, non-Linux builds, and older
    #      GCC rely on the explicit equivalents in this block (OpenSSF guide 3.26.2).
    warning_flags = [
        #	'-Wcast-align=strict',
        '-Wshadow=compatible-local',
        '-Wbidi-chars=any',  #rejects bidi override chars in source (Trojan Source); dropped by get_supported_arguments where unsupported
        '-Wvla',
        '-Wfloat-equal',
        '-Wnull-dereference',
        '-Wunused-const-variable',
        '-Wunused-but-set-variable',
        '-Wunused-parameter',
        '-Wunused-value',
        '-Wduplicated-cond',
        '-Wjump-misses-init',
        '-Wstringop-overflow',
        '-Wlogical-op',
        '-Wshift-overflow',
        '-Wshift-overflow=1',
        '-Wshift-overflow=2',
        '-Wdouble-promotion',
        '-Wformat-security',
        '-Wold-style-definition',
        '-Wstrict-prototypes',
        '-Wmissing-declarations',
        '-Wmissing-prototypes',
        '-Wchar-subscripts',
        '-Wundef',
        '-Wformat',
        '-Wformat=2',
        '-Wint-conversion',  #-Warith-conversion
        '-Wenum-conversion',
        '-Wfloat-conversion',
        '-Wint-to-pointer-cast',
        '-Wimplicit-fallthrough',
        '-fstrict-flex-arrays=3',
        '-fno-delete-null-pointer-checks',
        '-fno-strict-overflow',
        '-fno-strict-aliasing',
        '-ftrivial-auto-var-init=zero',
        '-Wtrampolines',  #GCC only at this time
        '-Werror=implicit',
        '-Werror=incompatible-pointer-types',
        '-Wincompatible-pointer-types-discards-qualifiers',
        '-Werror=int-conversion',
        '-Werror=implicit-int',
        '-Woverlength-strings',
        '-Wnewline-eof',
        '-Wno-c23-extensions',  #We do not want this warning since we are already checking for when C23 extensions are available before we use them. If not, we use a compiler specific definition, or make it an empty definition.
        '-Wparentheses',
        '-Wextra-semi',
        '-Wcast-qual',
        '-Werror=sometimes-uninitialized',
        '-Wuninitialized',
        '-Wunevaluated-expression',
        '-Wunsequenced',
        '-Wvarargs',
        '-Wwrite-strings',
        '-Wrestrict',
        '-Wstringop-truncation',
        '-Werror=trigraphs',
        '-Wunreachable-code',
        '-Wcomment',
        '-Wsequence-point',
        '-Wreturn-type',
        '-Wpointer-bool-conversion',
        '-Wmismatched-dealloc',
        '-Wfree-nonheap-object',
        '-fnullability',
        '-Wnullability',  # Warnings for nullability annotations
        '-Wnullability-completeness',  # Warn if nullability annotations are incomplete
        '-Wnullability-completeness-on-arrays',  # Warn if nullability annotations are incomplete
        # '-Wnullable-to-nonnull-conversion', # Basically warns so you have to cast to the correct nullability type. Not needed today -TJE
        #'-Wswitch-enum', # too noisy for now - TJE
        '-Walloc-zero',
        '-Walloc-size',
        '-Wcalloc-transposed-args',
        '-Werror=alloca',  # Do not allow use of the alloca function
        '-Wstring-compare',  # Helps detect when strcmp is used when the programmer likely meant to use strncmp
        '-Wfortify-source',  # Clang specific (at least for now) but enables additional diagnostics.
    ]

    if get_option('cc-suggest-attribute')
        warning_flags += [
            '-Wsuggest-attribute=pure',
            '-Wsuggest-attribute=const',
            '-Wsuggest-attribute=noreturn',
            '-Wsuggest-attribute=returns_nonnull',
            '-Wmissing-noreturn',
            '-Wsuggest-attribute=malloc',
            '-Wsuggest-attribute=format',
            '-Wmissing-format-attribute',
            '-Wsuggest-attribute=cold',
            '-fipa-pure-const',
        ]
    endif

    if (c.get_id().contains('gcc') and c.version().version_compare('>=10.0')) or c.get_id().contains('clang')
        #only enable the sign conversion warning on GCC 10 and up because it is way too noisy on earlier GCC versions than it is useful-TJE
        #Clang supports it across all versions in our build matrix, so enable it there for parity
        warning_flags += '-Wsign-conversion'
    endif

    if c.get_id().contains('gcc') and c.version().version_compare('>=14.0') and target_machine.system() == 'linux'
        #KEEP IN SYNC: this -fhardened block is duplicated in 17 meson.build files (both repos)
        #GNU/Linux + GCC >= 14: -fhardened is fully supported only on GNU/Linux; elsewhere GCC
        #warns and applies it partially (GCC bug 126822/126823), so those targets use the
        #explicit (equal-or-stronger) flags appended later.
        #-Whardened + -Werror: false positive on GCC 14.2 (driver's own _FORTIFY_SOURCE),
        #clean on 16.2.1 (both confirmed in real builds; 15.x untested).
        #hardened_warn: 'disabled' (default) adds -Wno-hardened, 'auto' enables -Whardened
        #on GCC >= 15, 'enabled' enables it unconditionally.
        warning_flags += '-fhardened'
        if get_option('hardened_warn').enabled() or (
            get_option('hardened_warn').auto()
            and c.version().version_compare(
            '>=15.0',
                    )
        )
            warning_flags += '-Whardened'
        else
            warning_flags += '-Wno-hardened'
        endif
    else
        #-fhardened (above, where active) also enables _GLIBCXX_ASSERTIONS, so this
        #is only needed for toolchains that lack -fhardened
        warning_flags += '-D_GLIBCXX_ASSERTIONS'
    endif

    # ssp option: 'auto' (default) and 'enabled' both run the automatic
    # probing below; 'disabled' skips the whole block and builds SSP-free.
    if get_option('ssp').auto() or get_option('ssp').enabled()
        # Check if -fstack-protector-strong links or not - some systems support
        # the argument but are unable to link with it. Fall back to plain
        # -fstack-protector when strong is unavailable.
        # GCC's optimize attribute forces canary codegen on the probe function so
        # the check does not depend on the compiler's per-function protection
        # heuristics deciding that a small test function is not worth protecting.
        stack_protector_test_code = '''
        #if defined(__GNUC__) && !defined(__clang__)
        __attribute__((noinline, optimize("-fstack-protector-all")))
        #else
        __attribute__((noinline))
        #endif
        int ssp_probe(void)
        {
            volatile char buf[8];
            buf[0] = 1;
            buf[7] = 2;
            return buf[0] + buf[7];
        }
        int main(void) { return ssp_probe(); }
    '''
        # A link check rather than a compile: on some toolchains the SSP glue
        # symbols (__stack_chk_fail[_local], __stack_chk_guard) are only
        # provided by a static archive and must already resolve at link time
        # (see golang/go#58385).
        ssp_strong_ok = c.links(
            stack_protector_test_code,
            name: 'stack-protector-strong link support',
            args: ['-fstack-protector-strong'],
        )
        ssp_regular_ok = false
        if not ssp_strong_ok
            ssp_regular_ok = c.links(
                stack_protector_test_code,
                name: 'stack-protector link support',
                args: ['-fstack-protector'],
            )
        endif
        if ssp_strong_ok or ssp_regular_ok
            #On Solaris/illumos the SSP glue symbols (__stack_chk*) are only
            #resolved through the platform SSP support library and that only
            #reaches a ninja link line as an explicit library dependency, so
            #SSP is enabled only when the platform ships it.
            #ssp_support_dep propagates it to consumers of this library.
            ssp_available = true
            if target_machine.system() == 'sunos'
                #illumos (OmniOS, Tribblix, OpenIndiana) ships libssp_ns.a,
                #classic Oracle Solaris ships libssp.a
                ssp_available = false
                ssp_ns_dep = c.find_library('ssp_ns', required: false)
                if ssp_ns_dep.found()
                    ssp_support_dep = [ssp_ns_dep]
                    ssp_available = true
                else
                    ssp_dep = c.find_library('ssp', required: false)
                    if ssp_dep.found()
                        ssp_support_dep = [ssp_dep]
                        ssp_available = true
                    endif
                endif
            endif
            if ssp_available
                if ssp_strong_ok
                    warning_flags += '-fstack-protector-strong'
                else
                    #plain -fstack-protector only instruments functions with local char
                    #arrays of 8 bytes or more; tighten the threshold to 4 bytes
                    #per OpenSSF guide 3.14.2 (dropped if the toolchain lacks the param)
                    warning_flags += ['-fstack-protector', '--param=ssp-buffer-size=4']
                endif
            endif
        endif
    endif

    # Check if -fstack-clash-protection works or not. Some GCC for Windows
    # versions (see
    # https://gcc.gnu.org/bugzilla/show_bug.cgi?id=90458) accept the flag
    # and even link it, but the generated code crashes at runtime, so the
    # probe is also run when possible.
    # The large local buffer forces the stack probing code path the buggy
    # versions break.
    stack_clash_test_code = '''
        __attribute__((noinline)) int clash_probe(void)
        {
            volatile char buf[65536];
            buf[0] = 1;
            return buf[0];
        }
        int main(void) { return clash_probe() - 1; }
    '''
    if c.links(
        stack_clash_test_code,
        name: 'stack-clash-protection link support',
        args: ['-fstack-clash-protection'],
    )
        if meson.can_run_host_binaries()
            stack_clash_result = c.run(
                stack_clash_test_code,
                name: 'stack-clash-protection run support',
                args: [
                    '-fstack-clash-protection',
                ],
            )
            if stack_clash_result.returncode() == 0
                warning_flags += '-fstack-clash-protection'
            endif
        else
            #Host binaries cannot be executed in this environment - keep the flag, the link check passed
            warning_flags += '-fstack-clash-protection'
        endif
    endif

    if target_machine.cpu_family() == 'ppc64'
        #power pc builds generate a lot of warnings/notes about ABI changes since GCC-5
        #this flag is disabling them because this is way too noisy.
        warning_flags += ['-Wno-psabi']
    elif target_machine.cpu_family() == 'x86_64'
        warning_flags += ['-fcf-protection=full']  #this may be linux only at this time.
        #zero the callee-saved regs left by calls so they cannot seed ROP gadgets;
        #skipped on Clang < 16 (codegen bug) and dropped by get_supported_arguments on older GCC
        if not (c.get_id().contains('clang') and not c.version().version_compare('>=16.0'))
            warning_flags += '-fzero-call-used-regs=used-gpr'
        endif
    elif target_machine.cpu_family() == 'aarch64'
        warning_flags += ['-mbranch-protection=standard']
        if not (c.get_id().contains('clang') and not c.version().version_compare('>=16.0'))
            warning_flags += '-fzero-call-used-regs=used-gpr'
        endif
    endif

    linker_flags += ['-Wl,-z,noexecstack', '-Wl,-z,relro', '-Wl,-z,now']
    # lld-family linkers (lld-link for the MSVC interface, ld.lld for the GNU interface)
    # do not know --no-copy-dt-needed-entries: they warn and ignore it, so the support
    # probe "passes" (exit 0) and the flag ends up on every link line. lld already does
    # not copy DT_NEEDED entries by default; state it explicitly only for toolchains
    # where the probe genuinely validates it (older binutils < 2.22).
    if not c.get_linker_id().contains('lld')
        linker_flags += '-Wl,--no-copy-dt-needed-entries'
    endif
    #DF_1_NOOPEN (-z,nodlopen) is a build option so targets that must remain dlopen()-able
    #can disable it; --no-copy-dt-needed-entries is the binutils default since 2.22 but is
    #stated explicitly for systems that still link with older toolchains
    if get_option('nodlopen')
        linker_flags += '-Wl,-z,nodlopen'
    endif

    fortifytest = ''' #include <stdio.h>
                      int main() {
                          return 0;
                      }
                  '''
    fortifyresult = c.compiles(
        fortifytest,
        name: '_FORTIFY_SOURCE override',
        args: ['-U_FORTIFY_SOURCE', '-D_FORTIFY_SOURCE=5', '-Werror'],
    )
    if fortifyresult == true
        warning_flags += ['-U_FORTIFY_SOURCE', '-D_FORTIFY_SOURCE=3']
    endif
elif c.get_id().contains('msvc')
    #See here for enabling/disabling msvc warnings:
    #https://learn.microsoft.com/en-us/cpp/build/reference/compiler-option-warning-level?view=msvc-170
    #warnings off by default: https://learn.microsoft.com/en-us/cpp/preprocessor/compiler-warnings-that-are-off-by-default?view=msvc-170
    warning_flags = [
        #Turn off the following warnings. If using /wall in Windows, many of these show all over the Windows API
        #This is likely not an issue with meson, but matching VS project files for now
        '/wd4214',  # nonstandard extension used : bit field types other than int
        '/wd4201',  # nonstandard extension used : nameless struct/union
        '/wd4668',  # 'symbol' is not defined as a preprocessor macro, replacing with '0' for 'directives'. While like -Wundef, this creates too many warnings in system headers to use
        '/wd4820',  # 'bytes' bytes padding added after construct 'member_name'
        '/wd4710',  # 'function' : function not inlined
        '/wd5045',  # Compiler will insert Spectre mitigation for memory load if /Qspectre switch specified
        '/wd4711',  # function 'function' selected for inline expansion
        '/wd4324',  # 'struct_name' : structure was padded due to __declspec(align())
        '/wd4221',  # nonstandard extension used : 'identifier' : cannot be initialized using address of automatic variable
        '/wd4204',  # nonstandard extension used : non-constant aggregate initializer
        '/wd5105',  # macro expansion producing 'defined' has undefined behavior
        '/wd4746',  # volatile access of '<expression>' is subject to /volatile:[iso|ms] setting; consider using __iso_volatile_load/store intrinsic functions.
        #Turn on the following warnings to make the output more useful or like GCC/clang
        '/w34255',  # 'function' : no function prototype given: converting '()' to '(void)'
        '/w34062',  # enumerator 'identifier' in switch of enum 'enumeration' is not handled
        '/w34101',  # 'identifier' : unreferenced local variable
        '/w34189',  # 'identifier' : local variable is initialized but not referenced
        '/w35031',  # #pragma warning(pop): likely mismatch, popping warning state pushed in different file
        '/w35032',  # detected #pragma warning(push) with no corresponding #pragma warning(pop)
        '/w35262',  # implicit fall-through occurs here; are you missing a break statement? Use [[fallthrough]] when a break statement is intentionally omitted between cases
        '/w34255',  # 'function' : no function prototype given: converting '()' to '(void)' #NOTE: Only needed for /Wall, otherwise enabling can be good-TJE
        '/w34242',  # identifier conversion from type 1 to type 2, possible loss of data (matches -wconversion above)
        '/w34254',  # operator conversion from type 1 to type 2, possible loss of data (matches -wconversion above)
        '/w34287',  # operator: unsigned/negative constant mismatch (matches -wconversion above)
        '/w34296',  # operator: expression is always false
        '/w34365',  # action: conversion from type 1 to type 2, signed/unsigned mismatch (matches -wconversion above)
        '/w34388',  # implicit conversion warning during a comparison (matches -wconversion above)
        '/w34545',  # expression before comma evaluates to a function which is missing an argument list
        '/w34546',  # function call before comma missing argument list
        '/w34547',  # 'operator' : operator before comma has no effect; expected operator with side-effect
        '/w34548',  # expression before comma has no effect; expected expression with side-effect
        '/w34549',  # 'operator1': operator before comma has no effect; did you intend 'operator2'?
        '/w34574',  # 'identifier' is defined to be '0': did you mean to use '#if identifier'?
        '/w34605',  # 	'/Dmacro' specified on current command line, but was not specified when precompiled header was built
        '/w34555',  # expression has no effect; expected expression with side-effect
        '/w34774',  # 'string' : format string expected in argument number is not a string literal
        '/w34777',  # 'function' : format string 'string' requires an argument of type 'type1', but variadic argument number has type 'type2'
        '/w34826',  # Conversion from 'type1' to 'type2' is sign-extended. This may cause unexpected runtime behavior (more -wconversion)
        '/w35219',  # implicit conversion from 'type-1' to 'type-2', possible loss of data (-wconversion)
        '/w35240',  # 'attribute-name': attribute is ignored in this syntactic position
        '/w35245',  # 'function': unreferenced function with internal linkage has been removed
        '/w34555',  # expression has no effect; expected expression with side-effect
        '/w35264',  # 'variable-name': 'const' variable is not used
        '/w24302',  # 'conversion': truncation from 'type1' to 'type2'
        '/w14311',  # 'variable': pointer truncation from 'type' to 'type'
        '/w14312',  # 'operation': conversion from 'type1' to 'type2' of greater size
        '/w14319',  # 'operator': zero extending 'type1' to 'type2' of greater size
        #Treat the following as errors
        '/we4431',  # missing type specifier - int assumed. Note: C no longer supports default-int
        '/we4905',  # wide string literal cast to 'LPSTR'
        '/we4906',  # string literal cast to 'LPWSTR'
        '/we4837',  # trigraph detected: '??character' replaced by 'character'
        '/we4628',  # digraphs not supported with -Ze. Character sequence 'digraph' not interpreted as alternate token for 'char'
        '/we4289',  # nonstandard extension used : 'var' : loop control variable declared in the for-loop is used outside the for-loop scope
        '/we4464',  # relative include path contains '..'
        '/GS',  #security cookie for stack protection
        '/sdl',  #adds recommended security development lifecycle checks
        '/Qspectre',
        '/guard:cf',  #control flow guard
        '/d2guard4',  #control flow guard
    ]

    if target_machine.cpu_family() == 'x86_64' or target_machine.cpu_family() == 'x86'
        # https://learn.microsoft.com/en-us/cpp/build/reference/qintel-jcc-erratum?view=msvc-170
        warning_flags += '/QIntel-jcc-erratum'
    endif

    # MSVC defaults to old MSVC C compatibility which is mostly C89 with some newer C99/C11-ish support
    # Since we support older meson versions, we deal with this causing a warning over using the default_options to
    # set the C standard for the project.
    # Avoid /std:clatest because its draft feature set is unstable across MSVC releases.
    if c.has_argument('/std:c23')
        warning_flags += '/std:c23'
    elif c.has_argument('/std:c17')
        warning_flags += '/std:c17'
    elif c.has_argument('/std:c11')
        warning_flags += '/std:c11'
    endif

    linker_flags += [
        '/guard:cf',  #control flow guard
        '/SafeSEH',  #on by default in x64 so it is unrecognized otherwise.
        '/NXCOMPAT',  #data execution prevention
        '/dynamicbase',  #address space randomization
    ]
    #TODO: check compiler version to handle warnings that were off by default in earlier versions
    #ex: C4431 (level 4)	missing type specifier - int assumed. Note: C no longer supports default-int
    #    This was off by default in compilers before VS2012.
elif c.get_id().contains('xlc')
    #This section is for IBM's xlc compiler and warning options it may need.
    #NOTE: xlcclang should be handled above
    #See following links:
    #https://www.ibm.com/docs/en/xl-c-and-cpp-aix/16.1?topic=reference-supported-xl-compiler-options-by-different-invocations
    #https://www.ibm.com/docs/en/xl-c-and-cpp-aix/16.1?topic=end-mapping-legacy-xl-compiler-options-gcc-options
    #https://www.ibm.com/docs/en/xl-c-and-cpp-aix/16.1?topic=reference-individual-xl-compiler-option-descriptions
    warning_flags = []
endif

add_project_arguments(c.get_supported_arguments(warning_flags), language: 'c')
add_project_link_arguments(c.get_supported_link_arguments(linker_flags), language: 'c')

if get_option('debug')
    add_project_arguments('-D_DEBUG', language: 'c')
endif

global_cpp_args = []

# Work around for pre-GCC5 to use a newer standard to compile.
# This generates a warning over using build-in c_std option, but
# we live with that for now since we support older meson versions presently.
if not (target_machine.system() == 'sunos') and c.get_id().contains('gcc')
    if c.version().version_compare('<5.0')
        # 4.7.4+ has C11 support, but c89 is the default standard so we need to change it.
        if c.has_argument('-std=gnu11')
            add_project_arguments('-std=gnu11', language: 'c')
        elif c.has_argument('-std=gnu99')
            # Add this argument to the list since C99 is a minimum required C compiler standard
            add_project_arguments('-std=gnu99', language: 'c')
        else
            error('C99/GNU99 standard is required but was not able to be set!')
        endif
    endif
endif

src_files = [
    'src/adapter_info.c',
    'src/asmedia_nvme_helper.c',
    'src/ata_cmds.c',
    'src/ata_helper.c',
    'src/ata_legacy_cmds.c',
    'src/cmds.c',
    'src/common_public.c',
    'src/cypress_legacy_helper.c',
    'src/iodata_legacy_helper.c',
    'src/jmicron_legacy_helper.c',
    'src/jmicron_nvme_helper.c',
    'src/logitec_legacy_helper.c',
    'src/realtek_nvme_helper.c',
    'src/nec_legacy_helper.c',
    'src/nvme_cmds.c',
    'src/nvme_helper.c',
    'src/prolific_legacy_helper.c',
    'src/psp_legacy_helper.c',
    'src/raid_scan_helper.c',
    'src/sata_helper_func.c',
    'src/sat_helper.c',
    'src/scsi_cmds.c',
    'src/scsi_helper.c',
    'src/sntl_helper.c',
    'src/sunplus_legacy_helper.c',
    'src/tdevice_accessors.c',
    'src/ti_legacy_helper.c',
    'src/usb_hacks.c',
]

# Handle various options related to NVMe passthrough support, CISS support, CSMI support, etc. All of these SHOULD be on by default but can be disabled.
nvmesupport = get_option('nvmept')
if nvmesupport.disabled()
    add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
endif
csmisupport = get_option('csmiraid')
if csmisupport.enabled()
    add_project_arguments('-DENABLE_CSMI', language: 'c')
    src_files += [
        'src/csmi_helper.c',
        'src/csmi_legacy_pt_cdb_helper.c',
    ]
endif
cisssupport = get_option('cissraid')
irstsupport = get_option('irstpt')
ofnvmesupport = get_option('ofnvme')
winoverlappedsupport = get_option('win_overlapped')

os_deps = []

if target_machine.system() == 'linux'
    src_files += ['src/sg_helper.c', 'src/posix_common_lowlevel.c', 'src/nix_mounts.c']
    if cisssupport.enabled()
        add_project_arguments('-DENABLE_CISS', language: 'c')
        src_files += ['src/ciss_helper.c']
    endif
    if nvmesupport.enabled()
        if c.check_header('linux/nvme_ioctl.h')
            global_cpp_args += ['-DSEA_NVME_IOCTL_H']
        elif c.check_header('linux/nvme.h')
            global_cpp_args += ['-DSEA_NVME_H']
        elif c.check_header('uapi/nvme.h')
            global_cpp_args += ['-DSEA_UAPI_NVME_H']
        else
            add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
            message('Auto-disabling NVMe support as no ioctl header can be found')
        endif
    endif
elif target_machine.system() == 'freebsd' or target_machine.system() == 'dragonfly'
    src_files += ['src/cam_helper.c', 'src/posix_common_lowlevel.c', 'src/nix_mounts.c']
    cam_dep = c.find_library('cam')
    os_deps += [cam_dep]
    #TODO: Need to do some testing on FreeBSD before we allow this
    # if cisssupport.enabled()
    #   add_project_arguments('-DENABLE_CISS', language : 'c')
    #   src_files += ['src/ciss_helper.c']
    # endif
    if not c.check_header('dev/nvme/nvme.h')
        add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
        message('Auto-disabling NVMe support as no ioctl header can be found')
    endif
elif target_machine.system() == 'openbsd' or target_machine.system() == 'netbsd'
    src_files += [
        'src/bsd_ata_passthrough.c',
        'src/bsd_scsi_passthrough.c',
        'src/netbsd_openbsd_helper.c',
        'src/posix_common_lowlevel.c',
        'src/nix_mounts.c',
    ]
    add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
    message('Auto-disabling NVMe support as no ioctl header can be found')
    #TODO: might need -lutil. Not sure yet-TJE
elif target_machine.system() == 'sunos'
    src_files += ['src/uscsi_helper.c', 'src/posix_common_lowlevel.c', 'src/nix_mounts.c']
    add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
    message('Auto-disabling NVMe support as no ioctl header can be found')
    #TODO: Need to do some testing on Illumos before we allow this
    # if cisssupport.enabled()
    #   add_project_arguments('-DENABLE_CISS', language : 'c')
    #   src_files += ['src/ciss_helper.c']
    # endif
elif target_machine.system() == 'aix'
    src_files += ['src/aix_helper.c', 'src/posix_common_lowlevel.c']
    odm_dep = c.find_library('odm')
    os_deps += [odm_dep]
    cfg_dep = c.find_library('cfg')
    os_deps += [cfg_dep]
    if not c.check_header('sys/nvme.h')
        add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
        message('Auto-disabling NVMe support as no ioctl header can be found')
    endif
elif target_machine.system() == 'windows'
    src_files += ['src/win_helper.c']
    if winoverlappedsupport.disabled()
        add_project_arguments('-DWINDOWS_DISABLE_OVERLAPPED', language: 'c')
    endif
    if c.get_define('__MINGW32__') != ''
        #BR note: -D_WIN32_WINNT=0x0601 fixes unknown Windows version in winioctl.h and errors such as unknown type name ‘PDEVICE_LB_PROVISIONING_DESCRIPTOR’
        add_project_arguments('-D_WIN32_WINNT=0x0601', language: 'c')
        cfgmgr32 = c.find_library('cfgmgr32')
        os_deps += [cfgmgr32]
        #TODO: Need to figure out a better way to detect when it is possible to include NVMe passthrough support with MinGW
        add_project_arguments('-DDISABLE_NVME_PASSTHROUGH', language: 'c')
        message('Auto-disabling NVMe support as no ioctl header can be found')
    endif
    if irstsupport.enabled()
        add_project_arguments('-DENABLE_INTEL_RST', language: 'c')
        src_files += ['src/intel_rst_helper.c']
    endif
    if ofnvmesupport.enabled()
        add_project_arguments('-DENABLE_OFNVME', language: 'c')
        src_files += ['src/of_nvme_helper.c']
    endif
    global_cpp_args += ['-D_CRT_NONSTDC_NO_DEPRECATE', '-D_CRT_SECURE_NO_WARNINGS', '-D_UNICODE', '-DUNICODE']
endif  # TODO UEFI and vmware

defaultlib = get_option('default_library')

build_c_args = []
dep_c_args = []

if defaultlib == 'static'
    # no additional args required
elif defaultlib == 'shared'
    build_c_args += ['-DEXPORT_OPENSEA_TRANSPORT']
    dep_c_args += ['-DIMPORT_OPENSEA_TRANSPORT']
else
    error(
        'Invalid default_library option value for this project. Please set shared or static, but not both: ' + defaultlib,
    )
endif

opensea_common = subproject('opensea-common')
opensea_common_dep = opensea_common.get_variable('opensea_common_dep')

incdir = include_directories('include', 'include/vendor')

opensea_transport_lib = library(
    'opensea-transport',
    src_files,
    c_args: global_cpp_args + build_c_args,
    dependencies: [opensea_common_dep, os_deps],
    include_directories: incdir,
    gnu_symbol_visibility: 'hidden',
)

opensea_transport_dep = declare_dependency(
    link_with: opensea_transport_lib,
    compile_args: global_cpp_args + dep_c_args,
    dependencies: [os_deps, ssp_support_dep],
    include_directories: incdir,
)
