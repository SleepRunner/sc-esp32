file(GLOB FONTS "fonts/*.c")
idf_component_register(SRCS "src/ui.c" ${FONTS} INCLUDE_DIRS "include" REQUIRES core lvgl__lvgl)
