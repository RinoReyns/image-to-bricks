itb_add_module(
    numeric
    SOURCES
        convolve.cpp
        distance_transform.cpp
        gaussian_filter.cpp
        integer_division.cpp
        label.cpp
        morphology.cpp
        pairwise_sum.cpp
        structure.cpp
    DEPENDS itb::core
)
