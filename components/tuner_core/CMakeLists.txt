# Pure C, no ESP-IDF headers. Built by ESP-IDF as a component, and by host_test/ with plain gcc.
set(TUNER_CORE_SRCS notes.c window.c pitch.c analysis.c tuning.c)

if(ESP_PLATFORM)
    idf_component_register(SRCS ${TUNER_CORE_SRCS}
                           INCLUDE_DIRS include)
else()
    add_library(tuner_core STATIC ${TUNER_CORE_SRCS})
    target_include_directories(tuner_core PUBLIC include)
    target_link_libraries(tuner_core PUBLIC m)
endif()
