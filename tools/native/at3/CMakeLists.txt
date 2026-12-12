# Builds the atracdenc ATRAC3 encoder (https://github.com/dcherednik/atracdenc, LGPL-2.1, not vendored:
# pass its checkout as ATRACDENC_SRC, with the libgha submodule) for the XMB hover music (SND0.AT3).
# libsndfile is replaced by pcm_io_wav.cpp (16-bit PCM WAV only), so it builds with plain gcc, mingw and
# Emscripten. The converter runs it as a separate program: atracdenc -e atrac3 --container riff -i in.wav -o out.at3
cmake_minimum_required(VERSION 3.16)
project(ftl_atracdenc C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 11)
add_compile_options(-w)  # upstream code, not ours
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(NOT ATRACDENC_SRC)
  message(FATAL_ERROR "set ATRACDENC_SRC to an atracdenc checkout (with submodules)")
endif()
set(S "${ATRACDENC_SRC}/src")
if(WIN32)
  add_compile_definitions(PLATFORM_WINDOWS _CRT_SECURE_NO_WARNINGS)
  include_directories("${S}/platform/win/getopt")
endif()
include(CheckIncludeFiles)
check_include_files(alloca.h HAVE_ALLOCA_H)
if(HAVE_ALLOCA_H)
  add_compile_definitions(LIBGHA_HAVE_ALLOCA_H)
endif()
if(WIN32)
  add_compile_definitions(LIBGHA_PLATFORM_WINDOWS)
endif()
include_directories("${S}" "${S}/lib" "${S}/lib/liboma/include" "${S}/lib/fft/kissfft_impl")
set(FFT "${S}/lib/fft/kissfft_impl/kiss_fft.c" "${S}/lib/fft/kissfft_impl/tools/kiss_fftr.c")
set_source_files_properties(${FFT} PROPERTIES COMPILE_FLAGS -Dkiss_fft_scalar=float)
set(GHA "${S}/lib/libgha/src/gha.c" "${S}/lib/libgha/src/sle.c")
set_source_files_properties(${GHA} PROPERTIES COMPILE_FLAGS "-ffp-contract=off -I${S}/lib/libgha")
set(IMPL wav.cpp aea.cpp env.cpp transient_detector.cpp transient_spectral_upsampler.cpp atrac1denc.cpp
  atrac/at1/atrac1.cpp atrac/at1/atrac1_bitalloc.cpp atrac/at1/atrac1_dequantiser.cpp atrac/atrac_scale.cpp
  atrac/atrac_enc_cache.cpp atrac/atrac_psy_common.cpp oma.cpp rm.cpp at3.cpp raw.cpp atrac3denc.cpp
  atrac/at3/atrac3.cpp atrac/at3/atrac3_bitstream.cpp atrac/atrac3plus_pqf/atrac3plus_pqf.c
  atrac/at3p/ff/atrac3plusdsp.c atrac/at3p/at3p.cpp atrac/at3p/at3p_bitstream.cpp atrac/at3p/at3p_gha.cpp
  atrac/at3p/at3p_mdct.cpp atrac/at3p/at3p_tables.cpp lib/mdct/mdct.cpp lib/bs_encode/encode.cpp qmf/qmf.cpp
  lib/liboma/src/liboma.c lib/bitstream/bitstream.cpp main.cpp help.cpp)
list(TRANSFORM IMPL PREPEND "${S}/")
add_executable(atracdenc ${IMPL} ${FFT} ${GHA} pcm_io_wav.cpp)
set_target_properties(atracdenc PROPERTIES CXX_VISIBILITY_PRESET default)
if(WIN32)
  target_link_libraries(atracdenc shell32)
  target_link_options(atracdenc PRIVATE -static)
elseif(NOT EMSCRIPTEN)
  target_link_libraries(atracdenc m)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(atracdenc PRIVATE -static-libstdc++ -static-libgcc)  # runs on other distros
  endif()
endif()
if(EMSCRIPTEN)
  # ES module for the browser converter: new File system per instance, callMain(argv), FS for in/out files.
  target_compile_options(atracdenc PRIVATE -fexceptions)
  target_link_options(atracdenc PRIVATE -fexceptions -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=AtracDEnc
    -sINVOKE_RUN=0 -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web,worker,node
    "-sEXPORTED_RUNTIME_METHODS=['callMain','FS']")
  set_target_properties(atracdenc PROPERTIES SUFFIX ".mjs")
endif()
