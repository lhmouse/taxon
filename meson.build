## Copyright (C) 2024-2027 by LH_Mouse <lh_mouse@126.com>
##
## Permission to use, copy, modify, and/or distribute this
## software for any purpose with or without fee is hereby granted.
##
## THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL
## WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED
## WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL
## THE AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR
## CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM
## LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
## NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
## CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

project('taxon',
        'cpp',
        version: '1.1.alpha',
        license: 'BSD-3-Clause',
        default_options: [ 'cpp_std=c++17', 'warning_level=2' ],
        meson_version: '>= 1.3.0')

project_url = 'https://github.com/lhmouse/taxon'
project_bugs = 'lh_mouse@126.com'

#===========================================================
# Global configuration
#===========================================================

cxx = meson.get_compiler('cpp')
cxx_is_i386 = cxx.has_define('__i386__')
cxx_is_amd64 = cxx.has_define('__amd64__')

add_project_arguments(
    '-Winvalid-pch', '-D_FILE_OFFSET_BITS=64', '-D_POSIX_C_SOURCE=200809',
    '-D_XOPEN_SOURCE=700', '-D_DEFAULT_SOURCE', '-D_DARWIN_C_SOURCE',
    '-fno-elide-constructors', '-fvisibility-inlines-hidden', '-fstrict-aliasing',
    '-fstack-protector', '-fstrict-overflow', '-fmerge-all-constants',
    '-fno-rounding-math', '-fno-math-errno', '-fno-trapping-math',
    '-fno-semantic-interposition', '-fno-plt',
    '-fno-omit-frame-pointer', '-momit-leaf-frame-pointer',
    '-Werror=conversion', '-Werror=sign-compare', '-Werror=sign-conversion',
    '-Werror=write-strings', '-Werror=return-type', '-Werror=double-promotion',
    '-Werror=non-virtual-dtor', '-Wzero-as-null-pointer-constant',
    '-Wmissing-declarations', '-Wmissing-field-initializers', '-Wshadow',
    '-Wswitch-enum', '-Wunused-function', '-Wunused-label', '-Wunused-local-typedefs',
    '-Wunused-but-set-variable', '-Wunused-but-set-parameter', '-Wno-redundant-move',
    '-Wno-missing-braces',
    cxx.get_supported_arguments(
      '-masm=intel', '-msse4.2', '-fno-ident', '-fno-devirtualize-speculatively',
      '-fimplicit-constexpr', '-Wsuggest-attribute=noreturn', '-Wno-option-ignored',
      '-Wno-unused-command-line-argument', '-Wno-unqualified-std-cast-call',
      '-Wno-string-plus-int', '-Wno-bitwise-instead-of-logical'),
    language: 'cpp')

if get_option('enable-avx2') and (cxx_is_i386 or cxx_is_amd64)
  add_project_arguments('-mavx2', language: 'cpp')
endif

if get_option('enable-debug-checks')
  add_project_arguments('-D_GLIBCXX_DEBUG', '-D_LIBCPP_DEBUG', language: 'cpp')
endif

#===========================================================
# Build rules
#===========================================================

ver = { 'abi_major': meson.project_version().split('.')[0],
        'abi_minor': meson.project_version().split('.')[1],
        'abi_string': meson.project_version(),
        'project_url': project_url,
        'project_bugs': project_bugs }

install_headers('taxon.hpp')

dep_asteria = dependency('asteria')

lib_taxon = both_libraries('taxon',
      sources: [ 'taxon.cpp' ],
      dependencies: [ dep_asteria ],
      soversion: ver['abi_major'],
      version: '.'.join([ ver['abi_major'], ver['abi_minor'], '0' ]),
      install: true)

import('pkgconfig').generate(lib_taxon,
      name: 'taxon',
      libraries: [ '-lasteria' ],
      url: project_url,
      description: 'The Type Annotation eXtension for JSON (TAXON) library '
                   + 'encodes 64-bit integers, binary data, timestamps, etc. '
                   + 'in strict JSON syntax.')

test('test_main', executable('test_main',
      sources: [ 'test_main.cpp' ],
      dependencies: [ dep_asteria ],
      link_with: lib_taxon,
      build_by_default: false,
      install: false))

test('test_json', executable('test_json',
      sources: [ 'test_json.cpp' ],
      dependencies: [ dep_asteria ],
      link_with: lib_taxon,
      build_by_default: false,
      install: false))

