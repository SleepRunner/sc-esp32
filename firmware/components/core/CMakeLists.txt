idf_component_register(
    SRCS "src/snapshot.c" "src/grpc_frame.c" "src/link_state.c" "src/buttons.c" "src/format.c"
         "src/settings.c" "src/setup_page.c" "src/i18n.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "generated"
    PRIV_REQUIRES nanopb)
