# driveyes/src/dsp -- Driver's Eyes' 3D board: one TMS320C25. Included by driveyes/CMakeLists.txt; exports the library `s21_dsp`.
cmake_minimum_required(VERSION 3.10)
project(s21_dsp C)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CMAKE_C_STANDARD 11)
get_filename_component(S21_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
get_filename_component(S21_CS "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(S21_ENGINE_C25 "${S21_REPO}/engine/c25")

# THE DSP PROGRAM, TRANSLATED (HARD RULE 1): the shared ../tools/gen/c25_translate.py --game de turns the 0x1000 words the master
# 68000 uploads (its program ROM at 0x19D34) into gen/de_dsp.c: a static walk from the vectors plus tools/gen/de_dsp.cov (addresses
# only). Untranslated code TRAPS. gen/ is ROM-derived: never committed.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(DE_DSP_GEN ${S21_CS}/gen/de_dsp.c)
add_custom_command(OUTPUT ${DE_DSP_GEN}
  COMMAND ${Python3_EXECUTABLE} ${S21_REPO}/tools/gen/c25_translate.py --game de --roms extracted --cov tools/gen/de_dsp.cov
          --out gen/de_dsp.c --func de_dsp
  WORKING_DIRECTORY ${S21_CS}
  DEPENDS ${S21_REPO}/tools/gen/c25_translate.py ${S21_CS}/tools/gen/de_dsp.cov ${S21_CS}/extracted/de2-mp-ub.3j ${S21_CS}/extracted/de2-mp-lb.1j
  COMMENT "translating the DSP program")
set_source_files_properties(${DE_DSP_GEN} PROPERTIES COMPILE_OPTIONS "-O2;-w")

add_library(s21_dsp STATIC s21_dsp.c ${S21_ENGINE_C25}/c25_core.c ${DE_DSP_GEN})
target_include_directories(s21_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${S21_ENGINE_C25})
target_compile_options(s21_dsp PRIVATE -Wall -fno-strict-aliasing -fwrapv)
