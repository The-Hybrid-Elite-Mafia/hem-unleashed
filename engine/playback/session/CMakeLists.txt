# One running player: library, play order, sound engine and equalizer joined together. Both apps use this.
set(HEM_DSP "${HEM_DEPS}/../dsp" CACHE PATH "Folder made by deps/equalizer.sh")
add_subdirectory(${HEM_DSP} ${CMAKE_BINARY_DIR}/dsp EXCLUDE_FROM_ALL)
add_library(hem_session STATIC src/session.cpp src/options.cpp)
target_include_directories(hem_session PUBLIC include)
target_link_libraries(hem_session PUBLIC hem_library hem_playback hem::dsp)
target_compile_options(hem_session PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wshadow -Werror>)
set_target_properties(hem_session PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_EXTENSIONS OFF)
