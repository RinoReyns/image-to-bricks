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
        power_three_halves.cpp
        random/legacy_random_state.cpp
        random/python_random.cpp
        random/random_double.cpp
        structure.cpp
    DEPENDS itb::core
)
