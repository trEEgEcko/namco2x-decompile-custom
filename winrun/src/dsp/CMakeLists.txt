# winrun/src/dsp -- Winning Run's 3D board: one TMS320C25. Included by winrun/CMakeLists.txt; exports the library `s21_dsp`.
cmake_minimum_required(VERSION 3.10)
project(s21_dsp C)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CMAKE_C_STANDARD 11)
get_filename_component(S21_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
get_filename_component(S21_CS "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(S21_ENGINE_C25 "${S21_REPO}/engine/c25")

# THE DSP PROGRAM, TRANSLATED (HARD RULE 1): the shared ../tools/gen/c25_translate.py --game wr|wrgp|wr91 turns the 0x1000 words the
# master 68000 uploads into gen/<set>/wr_dsp.c: a static walk from the vectors plus tools/gen/<set>_dsp.cov (addresses only).
# Untranslated code TRAPS. gen/ is ROM-derived: never committed.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(WR_DSP_GAME_winrun wr)
set(WR_DSP_GAME_winrungp wrgp)
set(WR_DSP_GAME_winrun91 wr91)
set(WR_DSP_GEN ${S21_CS}/gen/${WR_SET}/wr_dsp.c)
add_custom_command(OUTPUT ${WR_DSP_GEN}
  COMMAND ${Python3_EXECUTABLE} ${S21_REPO}/tools/gen/c25_translate.py --game ${WR_DSP_GAME_${WR_SET}} --roms extracted/${WR_SET} --cov tools/gen/${WR_SET}_dsp.cov
          --out gen/${WR_SET}/wr_dsp.c --func wr_dsp
  WORKING_DIRECTORY ${S21_CS}
  DEPENDS ${S21_REPO}/tools/gen/c25_translate.py ${S21_CS}/tools/gen/${WR_SET}_dsp.cov
  COMMENT "translating the DSP program")
set_source_files_properties(${WR_DSP_GEN} PROPERTIES COMPILE_OPTIONS "-O2;-w")

add_library(s21_dsp STATIC s21_dsp.c ${S21_ENGINE_C25}/c25_core.c ${WR_DSP_GEN})
target_include_directories(s21_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${S21_ENGINE_C25} ${S21_CS}/src/board)
target_compile_options(s21_dsp PRIVATE -Wall -fno-strict-aliasing -fwrapv)
