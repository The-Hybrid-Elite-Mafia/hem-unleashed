# Small build file of ours for the unmodified libopenmpt sources.
cmake_minimum_required(VERSION 3.22)
project(hem_openmpt C CXX)
set(OMPT "" CACHE PATH "libopenmpt source folder")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
file(GLOB SRC
  ${OMPT}/src/openmpt/all/*.cpp ${OMPT}/src/openmpt/base/*.cpp ${OMPT}/src/openmpt/logging/*.cpp
  ${OMPT}/src/openmpt/random/*.cpp ${OMPT}/common/*.cpp ${OMPT}/src/openmpt/fileformat_base/*.cpp
  ${OMPT}/src/openmpt/soundbase/*.cpp ${OMPT}/src/openmpt/soundfile_data/*.cpp ${OMPT}/soundlib/*.cpp
  ${OMPT}/soundlib/plugins/*.cpp ${OMPT}/soundlib/plugins/dmo/*.cpp ${OMPT}/sounddsp/*.cpp
  ${OMPT}/libopenmpt/*.cpp)
list(FILTER SRC EXCLUDE REGEX "libopenmpt_test|plugin-stub")
add_library(openmpt STATIC ${SRC} ${OMPT}/include/miniz/miniz.c
  ${OMPT}/include/minimp3/minimp3.c ${OMPT}/include/stb_vorbis/stb_vorbis.c)
target_include_directories(openmpt PRIVATE ${OMPT} ${OMPT}/src ${OMPT}/common ${OMPT}/include)
target_compile_definitions(openmpt PRIVATE LIBOPENMPT_BUILD MPT_WITH_MINIZ MPT_WITH_MINIMP3
  MPT_WITH_STBVORBIS STB_VORBIS_NO_PULLDATA_API STB_VORBIS_NO_STDIO)
target_compile_options(openmpt PRIVATE -w)
if(WIN32)
  target_compile_definitions(openmpt PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00 UNICODE _UNICODE NOMINMAX)
endif()
install(TARGETS openmpt ARCHIVE DESTINATION lib)
install(FILES ${OMPT}/libopenmpt/libopenmpt.h ${OMPT}/libopenmpt/libopenmpt_config.h
  ${OMPT}/libopenmpt/libopenmpt_version.h DESTINATION include/libopenmpt)
