itb_add_module(
    analysis
    SOURCES
        build_order.cpp
        contact_graph.cpp
        hanging_groups.cpp
        owned_layers.cpp
        qhull_2d.cpp
        qhull_add_point.cpp
        qhull_facet_list.cpp
        qhull_merge.cpp
        qhull_search.cpp
        stability.cpp
        stability_rows.cpp
        support_hull.cpp
    DEPENDS itb::numeric itb::core
)
