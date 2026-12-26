itb_add_module(
    analysis
    SOURCES
        contact_graph.cpp
        qhull_2d.cpp
        qhull_add_point.cpp
        qhull_facet_list.cpp
        qhull_merge.cpp
        qhull_search.cpp
        stability.cpp
        stability_rows.cpp
        support_hull.cpp
    DEPENDS itb::core itb::numeric
)
