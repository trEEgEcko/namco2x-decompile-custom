# Winning Run (Namco System 21) -- the top build, for ONE of the three sets:  cmake -S winrun -B winrun/build-<set> -DWR_SET=<set>
# (winrun = Winning Run 1988 World, winrungp = Suzuka Grand Prix 1989, winrun91 = Winning Run '91). Each set's lifted programs are in
# gen/<set>/, its ROMs in extracted/<set>/ (src/board/wr_set.c names them).
#
# THE THREE 68000s (master, slave, GPU): each lifted program becomes ONE relocatable unit -- gen/c{m,s,g}_lifted*.c + its own copy of
# the shared runtime (engine/lift_cpu.c, engine/lift_env.c) + src/cpu68/s21_cpu_glue.c -- partially linked (ld -r) with every symbol
# but the s21_cpuN_* API made local (objcopy --keep-global-symbols), so the register files and shadow stacks stay apart with the
# shared runtime used unchanged.
cmake_minimum_required(VERSION 3.16)
project(winrun C)
if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/src/snd/s21_ym.cpp AND NOT WIN32)   # DEV only: the ymfm oracle (src/snd, opm_gate / S21_OPM_ORACLE); the game is all C
  enable_language(CXX)
endif()
if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
  message(FATAL_ERROR "gcc required (the lifted code uses computed labels and statement expressions)")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CMAKE_C_STANDARD 11)
set(ENG ${CMAKE_CURRENT_LIST_DIR}/../engine)
file(COPY ${CMAKE_CURRENT_LIST_DIR}/../third_party/fonts DESTINATION ${CMAKE_BINARY_DIR})   # the menu's font (engine/eng_console.h), beside the program
set(CS ${CMAKE_CURRENT_LIST_DIR})
set(WR_SET winrun CACHE STRING "which Winning Run: winrun, winrungp or winrun91")
set(WR_SETS winrun winrungp winrun91)
set(WR_EXES wrn wrngp wrn91)
list(FIND WR_SETS ${WR_SET} WR_SET_N)
if(WR_SET_N LESS 0)
  message(FATAL_ERROR "WR_SET must be winrun, winrungp or winrun91")
endif()
list(GET WR_SETS ${WR_SET_N} WR_SET)
# the program's own name (Windows: wrn.exe / wrngp.exe / wrn91.exe), not Cyber Sled's cs21: each set's settings, NVRAM and log
# beside a program of its own
list(GET WR_EXES ${WR_SET_N} S21_EXE)
set(GEN ${CS}/gen/${WR_SET})
add_compile_definitions(WR_SET_N=${WR_SET_N})
add_compile_options(-fno-strict-aliasing -fwrapv)
# PORTABLE (default ON): bind glibc symbols to baseline versions so a binary built here runs on glibc >= 2.34 (the Steam Deck included);
# the same ../include/glibc_compat.h every game uses
option(PORTABLE "Bind glibc symbols to baseline versions (runs on glibc >= 2.34)" ON)
if(PORTABLE AND NOT WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
  add_compile_options(-include ${CS}/../include/glibc_compat.h)
endif()
# Windows (MinGW-w64, ../build-windows.sh): the few POSIX calls mapped in ../include/win_compat.h (force-included everywhere, the lifted
# units too), no console window, everything linked statically; OpenGL resolved at run time (engine/gl_dyn.c) so the bundled Mesa can
# stand in. The two 68000 coroutines use Win32 fibers there (src/cpu68/s21_cpu_glue.c).
if(WIN32)
  add_compile_options(-include ${CS}/../include/win_compat.h)
  add_link_options(-mwindows -static-libgcc -static-libstdc++ -static)
endif()

# the partial link uses the toolchain's own binutils (x86_64-w64-mingw32-ld / -objcopy when cross-building for Windows)
set(S21_LD ld)
set(S21_OBJCOPY objcopy)
if(CMAKE_LINKER)
  set(S21_LD ${CMAKE_LINKER})
endif()
if(CMAKE_OBJCOPY)
  set(S21_OBJCOPY ${CMAKE_OBJCOPY})
endif()
function(s21_cpu_unit N base variant)
  set(lib s21u_${variant}_${N})
  file(GLOB lifted ${GEN}/${base}_lifted*.c)   # tools/gen/lift68k.py: <base>_lifted_NN.c + <base>_lifted_tab.c
  add_library(${lib} OBJECT ${lifted} ${ENG}/lift_cpu.c ${ENG}/lift_env.c ${CS}/src/cpu68/s21_cpu_glue.c)
  target_include_directories(${lib} PRIVATE ${ENG} ${GEN} ${CS}/src/cpu68)
  target_compile_definitions(${lib} PRIVATE S21_CPU=${N} LIFT_LAST_PC RR_SP_RESET_HOOK)   # LIFT_LAST_PC: s21_cpuN_pc, the instruction last
                                                                                     # started; RR_SP_RESET_HOOK: engine/lift_rt.h
  if(WIN32)   # MinGW reaches extern data through .refptr stubs, which the partial link + symbol localising below leaves unrelocated
    target_compile_options(${lib} PRIVATE -mcmodel=small)   # (CyberSled.exe read address -1); small = direct RIP-relative access
  endif()
  if(variant STREQUAL "trace")
    target_compile_definitions(${lib} PRIVATE RR_TRACE)
  endif()
  set_source_files_properties(${lifted} TARGET_DIRECTORY ${lib} PROPERTIES COMPILE_OPTIONS "-O1;-w")
  set_source_files_properties(${ENG}/lift_cpu.c ${ENG}/lift_env.c TARGET_DIRECTORY ${lib} PROPERTIES COMPILE_OPTIONS "-Dgetenv=s21_unit_getenv")
  set(keep ${CMAKE_CURRENT_BINARY_DIR}/keep_${N}.txt)
  set(syms "")
  foreach(s reset run halted reg sr set_frame traps env_init env_active hooks pc set_crash_hook)
    string(APPEND syms "s21_cpu${N}_${s}\n")
  endforeach()
  file(WRITE ${keep} "${syms}")
  set(out ${CMAKE_CURRENT_BINARY_DIR}/${lib}.o)
  add_custom_command(OUTPUT ${out}
    COMMAND ${S21_LD} -r -o ${out}.raw $<TARGET_OBJECTS:${lib}>
    COMMAND ${S21_OBJCOPY} --keep-global-symbols=${keep} ${out}.raw ${out}
    COMMAND ${CMAKE_COMMAND} -E remove ${out}.raw
    DEPENDS ${lib} $<TARGET_OBJECTS:${lib}> ${keep}
    COMMAND_EXPAND_LISTS VERBATIM)
  add_custom_target(${lib}_unit DEPENDS ${out})
  set(${lib}_O ${out} PARENT_SCOPE)
endfunction()

s21_cpu_unit(0 cm game)
s21_cpu_unit(1 cs game)
s21_cpu_unit(2 cg game)

set(BOARD ${CS}/src/board/s21_board.c ${CS}/src/board/wr_set.c ${CS}/src/link/s21_link.c ${ENG}/c139.c)   # link: the shared C139
set(MODINC ${CS}/src/dsp ${CS}/src/snd ${CS}/src/io ${CS}/src/link ${CS}/src/board)     # the modules' headers are the board's interface to them

# THE GAME: both lifted 68000s, the board, the window (engine/ss22_host.c with the shared Nuklear menu and display modes), the picture
# (src/video, module C) and -- when present -- the DSP (B), sound and I/O (D) modules, which replace the weak stubs.
if(WIN32)                                              # Windows: SDL2 linked statically (pkg-config --static), like every game
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SDL2 REQUIRED sdl2)
  set(SDL2_LIBRARIES ${SDL2_STATIC_LDFLAGS})
  set(ZLIB_USE_STATIC_LIBS ON)
else()
  find_package(SDL2 REQUIRED)
endif()
set(OpenGL_GL_PREFERENCE GLVND)
find_package(OpenGL REQUIRED)
find_package(ZLIB REQUIRED)                            # the first-run ROM unpacker (engine/romzip.c)
if(EXISTS ${CS}/src/video/s21_video.c)
  add_subdirectory(${CS}/src/video ${CMAKE_CURRENT_BINARY_DIR}/video)
endif()
set(HOST_ENG ${ENG}/ss22_host.c ${ENG}/eng_ffb.c ${ENG}/render_target.c ${ENG}/post_gl.c ${ENG}/audio_out.c ${ENG}/eng_cfg.c ${ENG}/eng_display.c ${ENG}/eng_ui.c ${ENG}/eng_crosshair.c
             ${ENG}/quad_gl.c ${ENG}/tex_bake.c ${ENG}/geo_hw.c ${ENG}/eng.c
             ${ENG}/lan139.c ${ENG}/link_net.c ${ENG}/link_host.c)    # (our fork: the menu's link lights live in link_host.c) the shared GL rasteriser: the 3D of the GL picture (src/video/s21_video_gl.c)
set_source_files_properties(${HOST_ENG} PROPERTIES COMPILE_OPTIONS "-Wno-unused-variable;-Wno-unused-function;-Wno-misleading-indentation")
set(HOST_ROMZIP ${CS}/src/host/cs21_roms.c ${ENG}/romzip.c ${ENG}/win_startup.c)  # first run: the ROMs out of MAME's zips; Windows start-up (own folder, log file)
if(WIN32)
  set(CS21_GL_SRC ${ENG}/gl_dyn.c)                     # OpenGL resolved at run time (the bundled Mesa can stand in)
  set(CS21_GL_LIB "")
  set(CS21_SYS_LIB ws2_32)                             # Winsock: the C139 link's UDP transport, online play
else()
  set(CS21_GL_SRC "")
  set(CS21_GL_LIB OpenGL::GL)
  set(CS21_SYS_LIB "")
endif()
add_executable(${S21_EXE} ${HOST_ROMZIP} ${CS21_GL_SRC} ${CS}/src/host/cs21_main.c ${CS}/src/link/s21_lanlink.c ${CS}/src/host/s21_glutil.c ${CS}/src/host/s21_input.c ${CS}/src/host/s21_cabinet.c ${CS}/src/host/s21_rec.c ${ENG}/twin_stick.c ${HOST_ENG} ${BOARD}
                    ${s21u_game_0_O} ${s21u_game_1_O} ${s21u_game_2_O})
set_source_files_properties(${s21u_game_0_O} ${s21u_game_1_O} ${s21u_game_2_O} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
add_dependencies(${S21_EXE} s21u_game_0_unit s21u_game_1_unit s21u_game_2_unit)
target_compile_definitions(${S21_EXE} PRIVATE S21_WITH_HOST)
target_include_directories(${S21_EXE} PRIVATE ${CS}/src/board ${CS}/src/cpu68 ${CS}/src/host ${ENG} ${MODINC} ${SDL2_INCLUDE_DIRS})
target_link_libraries(${S21_EXE} s21_video ${SDL2_LIBRARIES} ${CS21_GL_LIB} ZLIB::ZLIB ${CS21_SYS_LIB} m)
foreach(m dsp snd)                                     # the modules' libraries (src/snd also builds s21_io, the C65)
  add_subdirectory(${CS}/src/${m} ${CMAKE_CURRENT_BINARY_DIR}/${m})
endforeach()
target_link_libraries(${S21_EXE} s21_dsp s21_snd s21_io)
