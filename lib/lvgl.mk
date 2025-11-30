LIBRARY = lvgl

lvgl_SOURCES = $(shell cd $(top_srcdir)$(srcdir) && find lvgl/src -type f -name '*.c')
lvgl_HEADERS = lvgl
