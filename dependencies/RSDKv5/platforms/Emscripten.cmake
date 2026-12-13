# SPDX-License-Identifier: MIT
# sonicmania-mobile: WebAssembly build (emcmake cmake ... -DPLATFORM=Emscripten -DRETRO_SUBSYSTEM=SDL2 -DGAME_STATIC=ON)
add_executable(${RETRO_TARGET} ${RETRO_FILES})

set(RETRO_SUBSYSTEM "SDL2" CACHE STRING "The subsystem to use" FORCE)
set(DEP_PATH android)            # reuse the vendored libogg/libtheora sources
set(COMPILE_OGG TRUE)
set(COMPILE_THEORA TRUE)
set(OGG_FLAGS -O3 -w)
set(THEORA_FLAGS -O3 -w)

set(EM_FLAGS -sUSE_SDL=2)
target_compile_options(${RETRO_TARGET} PRIVATE ${EM_FLAGS})
target_link_options(${RETRO_TARGET} PRIVATE
    ${EM_FLAGS}
    -sASYNCIFY=1
    -sASYNCIFY_IGNORE_INDIRECT=1
    -sEMULATE_FUNCTION_POINTER_CASTS=1
    -sBINARYEN_EXTRA_PASSES=--pass-arg=max-func-params@32
    -sASYNCIFY_STACK_SIZE=65536
    -sALLOW_MEMORY_GROWTH=1
    -sINITIAL_MEMORY=268435456
    -sMAXIMUM_MEMORY=2147483648
    -sSTACK_SIZE=1048576
    -sINVOKE_RUN=0
    -sEXIT_RUNTIME=0
    -sFORCE_FILESYSTEM=1
    -sMODULARIZE=0
    -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_web_set_touchpad,_web_set_game_speed,_web_map_ready,_web_map_mute,_web_map_scenes,_web_map_load,_web_map_status,_web_map_info,_web_map_render,_web_map_render_mip,_web_map_sprite,_web_map_backdrop,_web_map_available,_web_map_pause,_web_map_player,_web_set_zoom,_web_set_loose_camera,_web_set_jump_volume,_web_set_music_volume,_web_get_emeralds,_web_set_no_flight_assist,_web_set_flight_cancel,_web_set_sfx_volume,_web_set_aspect
    -sEXPORTED_RUNTIME_METHODS=callMain,FS,IDBFS,UTF8ToString,HEAPU8
    -lidbfs.js
)
set_target_properties(${RETRO_TARGET} PROPERTIES SUFFIX ".js")
