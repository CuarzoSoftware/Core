#include <CZ/Core/CZAdaptive.h>
#include <CZ/Core/CZAlignment.h>
#include <CZ/Core/CZAssetManager.h>
#include <CZ/Core/CZBattery.h>
#include <CZ/Core/CZBorderRadius.h>
#include <CZ/Core/CZCursorShape.h>
#include <CZ/Core/CZRRect.h>
#include <CZ/Core/CZTime.h>
#include <CZ/Core/CZTransform.h>
#include <CZ/Core/Utils/CZColorUtils.h>
#include <CZ/Core/Utils/CZMathUtils.h>
#include <CZ/Core/Utils/CZRegionUtils.h>
#include <CZ/Core/Utils/CZSetUtils.h>
#include <CZ/Core/Utils/CZStringUtils.h>
#include <CZ/Core/Utils/CZVectorUtils.h>
#include <CZ/skia/core/SkRegion.h>
#include <gtest/gtest.h>
#include <set>

using namespace CZ;

TEST(Bitset, Flags)
{
    CZBitset<CZEdge> edges;
    EXPECT_TRUE(edges.isEmpty());
    edges.add(CZEdgeTop | CZEdgeLeft);
    EXPECT_TRUE(edges.has(CZEdgeTop | CZEdgeRight));
    EXPECT_FALSE(edges.hasAll(CZEdgeTop | CZEdgeRight));
    EXPECT_TRUE(EdgeIsCorner(edges));
    EXPECT_EQ(AlignmentFromEdges(edges), CZAlignTopLeft);
    edges.setFlag(CZEdgeRight, true);
    EXPECT_EQ(AlignmentFromEdges(edges), CZAlignTop);
    edges.remove(CZEdgeTop | CZEdgeRight);
    EXPECT_EQ(edges.get(), CZEdgeLeft);
    edges ^= CZEdgeLeft;
    EXPECT_TRUE(edges.isEmpty());
}

TEST(Geometry, RoundedRects)
{
    const auto rect { SkIRect::MakeWH(20, 10) };
    EXPECT_TRUE(CZRRect(rect, 5, 5, 5, 5).isValid());
    EXPECT_FALSE(CZRRect(rect, 6, 5, 5, 5).isValid());
    EXPECT_FALSE(CZRRect(rect, -1).isValid());
    EXPECT_FALSE(CZRRect(SkIRect::MakeWH(-1, 10)).isValid());
    EXPECT_NE(CZRRect(rect, 1), CZRRect(rect, 2));
    EXPECT_TRUE(CZBorderRadius(4).isUniform());
    EXPECT_EQ(CZBorderRadius::MakeTB(1, 2), CZBorderRadius(1, 1, 2, 2));
    EXPECT_EQ(CZBorderRadius::MakeLR(1, 2), CZBorderRadius(1, 2, 2, 1));
    EXPECT_EQ(CZBorderRadius(1, 7, 3, 4).max(), 7);
}

/* Regions */

static SkRegion Region(std::initializer_list<SkIRect> rects)
{
    SkRegion region;

    for (const auto &rect : rects)
        region.op(rect, SkRegion::kUnion_Op);

    return region;
}

static const SkISize Size { 100, 40 };

static SkISize Transformed(CZTransform transform)
{
    return Is90Transform(transform) ? SkISize { Size.height(), Size.width() } : Size;
}

TEST(Regions, Transforms)
{
    // 10 x 5 in the top-left corner
    const std::pair<CZTransform, SkIRect> expected[]
    {
        { CZTransform::Normal,     SkIRect::MakeXYWH(0, 0, 10, 5) },
        { CZTransform::Rotated90,  SkIRect::MakeXYWH(0, 90, 5, 10) },
        { CZTransform::Rotated180, SkIRect::MakeXYWH(90, 35, 10, 5) },
        { CZTransform::Rotated270, SkIRect::MakeXYWH(35, 0, 5, 10) },
        { CZTransform::Flipped,    SkIRect::MakeXYWH(90, 0, 10, 5) },
        { CZTransform::Flipped90,  SkIRect::MakeXYWH(0, 0, 5, 10) },
        { CZTransform::Flipped180, SkIRect::MakeXYWH(0, 35, 10, 5) },
        { CZTransform::Flipped270, SkIRect::MakeXYWH(35, 90, 5, 10) }
    };

    for (const auto &[transform, rect] : expected)
    {
        auto region { Region({ SkIRect::MakeLTRB(-20, -20, 10, 5) }) }; // Clipped
        CZRegionUtils::ApplyTransform(region, Size, transform);
        EXPECT_EQ(region, Region({ rect })) << TransformString(transform);
    }
}

TEST(Regions, RequiredTransformGoesFromOneToTheOther)
{
    const auto region { Region({ SkIRect::MakeXYWH(0, 0, 10, 5), SkIRect::MakeXYWH(30, 20, 7, 3) }) };

    for (int a = 0; a < 8; a++)
        for (int b = 0; b < 8; b++)
        {
            const auto from { CZTransform(a) }, to { CZTransform(b) };
            auto steps { region }, direct { region };
            CZRegionUtils::ApplyTransform(steps, Size, from);
            CZRegionUtils::ApplyTransform(steps, Transformed(from), RequiredTransform(from, to));
            CZRegionUtils::ApplyTransform(direct, Size, to);
            EXPECT_EQ(steps, direct) << TransformString(from) << " to " << TransformString(to);
        }
}

TEST(Regions, Scale)
{
    const auto region { Region({ SkIRect::MakeLTRB(2, 4, 6, 8), SkIRect::MakeLTRB(-10, 20, -4, 30) }) };
    auto doubled { region };
    CZRegionUtils::Scale(doubled, 2.f);
    EXPECT_EQ(doubled, Region({ SkIRect::MakeLTRB(4, 8, 12, 16), SkIRect::MakeLTRB(-20, 40, -8, 60) }));

    SkRegion back { SkIRect::MakeWH(500, 500) };
    CZRegionUtils::Scale(doubled, back, 0.5f);
    EXPECT_EQ(back, region);

    // Fractions: never smaller
    auto odd { Region({ SkIRect::MakeLTRB(1, 1, 3, 3) }) };
    CZRegionUtils::Scale(odd, 1.5f);
    EXPECT_EQ(odd, Region({ SkIRect::MakeLTRB(1, 1, 5, 5) }));

    auto axes { Region({ SkIRect::MakeLTRB(1, 1, 3, 3) }) };
    CZRegionUtils::Scale(axes, 2.f, 1.f);
    EXPECT_EQ(axes, Region({ SkIRect::MakeLTRB(2, 1, 6, 3) }));
    EXPECT_TRUE(CZRegionUtils::Empty().isEmpty());
}

TEST(Regions, ClosestPoint)
{
    const auto region { Region({ SkIRect::MakeLTRB(0, 0, 10, 10), SkIRect::MakeLTRB(20, 0, 30, 10) }) };
    EXPECT_EQ(CZRegionUtils::ClosestPointFrom(region, { 5, 5 }), (SkPoint { 5, 5 }));
    EXPECT_EQ(CZRegionUtils::ClosestPointFrom(region, { 13, 5 }), (SkPoint { 10, 5 }));
    EXPECT_EQ(CZRegionUtils::ClosestPointFrom(region, { 18, -5 }, 1.f), (SkPoint { 21, 1 }));
    EXPECT_EQ(CZRegionUtils::ClosestPointFrom({}, { 7, 7 }), (SkPoint { 7, 7 }));
}

/* Utils */

TEST(Utils, Colors)
{
    EXPECT_EQ(CZColorUtils::Mix(SK_ColorWHITE, SK_ColorBLACK, 2.f), SK_ColorWHITE);
    EXPECT_EQ(CZColorUtils::Mix(SK_ColorWHITE, SK_ColorBLACK, 0.f), SK_ColorBLACK);
    EXPECT_EQ(CZColorUtils::SrcOver(SK_ColorRED, SK_ColorBLUE), SK_ColorBLUE);
    EXPECT_EQ(CZColorUtils::SrcOver(SK_ColorRED, SK_ColorTRANSPARENT), SK_ColorRED);
    EXPECT_EQ(CZColorUtils::SrcOver(SK_ColorTRANSPARENT, SK_ColorTRANSPARENT), SK_ColorTRANSPARENT);
    EXPECT_EQ(CZColorUtils::StateSrcOver(SK_ColorWHITE, SK_ColorBLACK, 0.f), SK_ColorWHITE);
    EXPECT_TRUE(CZColorUtils::IsColorDark(SK_ColorBLUE));
    EXPECT_FALSE(CZColorUtils::IsColorDark(SK_ColorYELLOW));

    constexpr CZAdaptiveColor color { SK_ColorWHITE, SK_ColorBLACK };
    EXPECT_EQ(color.resolve(CZColorScheme::Dark), SK_ColorBLACK);
    EXPECT_EQ(color.resolve(CZColorScheme::Unknown), SK_ColorWHITE);
}

TEST(Utils, Containers)
{
    std::vector v { 1, 2, 3, 2 };
    CZVectorUtils::RemoveOne(v, 2);
    EXPECT_EQ(v, (std::vector { 1, 3, 2 }));
    EXPECT_TRUE(CZVectorUtils::RemoveOneUnordered(v, 1));
    EXPECT_EQ(v, (std::vector { 2, 3 }));
    EXPECT_TRUE(CZVectorUtils::RemoveOneUnordered(v, 3)); // The last one
    EXPECT_FALSE(CZVectorUtils::RemoveOneUnordered(v, 9));

    const std::set a { 1, 2, 3 }, b { 2, 3, 4, 5 };
    EXPECT_EQ(CZSetUtils::Intersect(a, b), (std::set { 2, 3 }));
    EXPECT_EQ(CZSetUtils::Union(a, b), (std::set { 1, 2, 3, 4, 5 }));
    EXPECT_EQ(CZMathUtils::DivCeil(10u, 3u), 4u);
    EXPECT_EQ(CZMathUtils::DivCeil(9u, 3u), 3u);
}

TEST(Utils, Strings)
{
    EXPECT_TRUE(CZStringUtils::CheckExtension("EGL_A  EGL_B EGL_CC", "EGL_CC"));
    EXPECT_FALSE(CZStringUtils::CheckExtension("EGL_A EGL_B EGL_CC", "EGL_C")); // Not a prefix
    EXPECT_FALSE(CZStringUtils::CheckExtension("", "EGL_C"));
    EXPECT_FALSE(CZStringUtils::CheckExtension(nullptr, "EGL_C"));
    EXPECT_EQ(CZStringUtils::SubStrAfterLastOf("/usr/lib/a.so", "/"), "a.so");
    EXPECT_EQ(CZStringUtils::SubStrAfterLastOf("a.so", "/"), "");
}

TEST(Utils, Assets)
{
    int made { 0 };
    CZAssetManager<int, const std::string &, int> assets { [&](const std::string &name, int size) -> std::shared_ptr<int>
    {
        made++;
        return name.empty() ? nullptr : std::make_shared<int>(size);
    } };

    auto a { assets.get("a", 1) };
    EXPECT_EQ(assets.get("a", 1), a);
    EXPECT_NE(assets.get("a", 2), a);
    EXPECT_EQ(made, 2);
    a.reset();
    EXPECT_EQ(*assets.get("a", 1), 1); // Nobody kept it: again
    EXPECT_EQ(made, 3);
    EXPECT_EQ(assets.get("", 1), nullptr);
    EXPECT_EQ(assets.get("", 1), nullptr);
    EXPECT_EQ(made, 5);
}

TEST(Utils, Names)
{
    EXPECT_EQ(CZBattery::IconName(100, CZBattery::Full), "battery-level-100-charged-symbolic");
    EXPECT_EQ(CZBattery::IconName(80, CZBattery::Full), "battery-level-80-plugged-in-symbolic");
    EXPECT_EQ(CZBattery::IconName(54.9, CZBattery::Discharging), "battery-level-50-symbolic");
    EXPECT_EQ(CZBattery::IconName(150, CZBattery::Charging), "battery-level-100-charging-symbolic");
    EXPECT_EQ(CZCursorShapeString(CZCursorShape::Default), "Default");

    for (UInt32 i = 1; i <= UInt32(CZCursorShape::MoveOrResize); i++)
        EXPECT_NE(CZCursorShapeString(CZCursorShape(i)), "Unknown") << i;

    EXPECT_EQ(CZCursorShapeString(CZCursorShape(999)), "Unknown");
}

TEST(Utils, Serials)
{
    const auto serial { CZTime::NextSerial() };
    EXPECT_NE(serial, 0u);
    EXPECT_NE(CZTime::NextSerial(), serial);
}
