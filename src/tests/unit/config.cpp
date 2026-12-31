#include <CZ/Core/Utils/CZConfigFile.h>
#include <gtest/gtest.h>
#include "TempDir.h"

using namespace CZ;

/* CZConfigFile */

TEST(ConfigFile, Parse)
{
    std::string seen;
    const auto add { [&](std::string_view group, std::string_view key, const std::string &value){
        seen += std::string(group) + "/" + std::string(key) + "/" + value + ";";
    } };

    CZConfigFile::Parse("a=1\r\n# b=2\n; c=3\n\n [ Group ] \n  key =  some value = 2 \nnothing\n=x\nlast=", add);
    EXPECT_EQ(seen, "/a/1;Group/key/some value = 2;Group//x;Group/last/;");

    seen.clear();
    CZConfigFile::Parse("[G\nDell = 27=false", add, CZConfigFile::Separator::Last);
    EXPECT_EQ(seen, "G/Dell = 27/false;");
}

TEST(ConfigFile, Values)
{
    EXPECT_TRUE(CZConfigFile::Bool("true") && CZConfigFile::Bool("1") && CZConfigFile::Bool("yes"));
    EXPECT_FALSE(CZConfigFile::Bool("") || CZConfigFile::Bool("false") || CZConfigFile::Bool("0"));

    EXPECT_EQ(CZConfigFile::Number("12 px", 0, 100, 5), 12);
    EXPECT_EQ(CZConfigFile::Number("+12", 0, 100, 5), 12);
    EXPECT_EQ(CZConfigFile::Number("-3", 0, 100, 5), 0);
    EXPECT_EQ(CZConfigFile::Number("1000", 0, 100, 5), 100);
    EXPECT_EQ(CZConfigFile::Number("x", 0, 100, 5), 5);
    EXPECT_EQ(CZConfigFile::Number("", 0, 100, 5), 5);
    EXPECT_DOUBLE_EQ(CZConfigFile::Number("0.25", 0., 1., 0.5), 0.25);
    EXPECT_DOUBLE_EQ(CZConfigFile::Number("nan", 0., 1., 0.5), 0.5);
}

TEST(ConfigFile, Missing)
{
    TempDir dir;
    EXPECT_FALSE(CZConfigFile::Read(dir.path / "none", [](std::string_view, std::string_view, const std::string &){ FAIL(); }));
}
