#include <gtest/gtest.h>

// Not gtest_main's: libcz-skia exports a main() too, and may be found first
int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
