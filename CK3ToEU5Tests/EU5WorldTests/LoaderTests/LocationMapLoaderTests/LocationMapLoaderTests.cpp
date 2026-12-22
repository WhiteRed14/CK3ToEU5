#include "LocationMapLoader/LocationMapLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>
using testing::ElementsAre;
using testing::Pair;
using testing::UnorderedElementsAre;

namespace
{
// Tiny PNGs made by a Python script with zlib, so that every PNG row filter and a pixel data split over two IDAT chunks are
// tried. This 4 x 5 RGB picture, one filter per row (None, Sub, Up, Average, Paeth), shows five locations:
//   A A B B
//   A A B B
//   C C B B
//   C C D D
//   C E D D
// A = 102030, B = ff0000, C = 00ff00, D = 0000ff, E = 808080.
const char rgbPng[] = "\x89\x50\x4e\x47\x0d\x0a\x1a\x0a\x00\x00\x00\x0d\x49\x48\x44\x52\x00\x00\x00\x04\x00\x00\x00\x05\x08\x02\x00\x00\x00\xed\xcf\xda\x8c\x00\x00\x00\x1c\x49\x44\x41\x54\x78\xda\x63\x10\x50\x30\x00\xa2\xff\x0c\x0c\x40\xc4\x08\x64\x31\x30\x30\xbc\x7f\x70\x01\x48\x32\x7d\xb8\x7f\x01\x64\x92\xef\x82\x00\x00\x00\x1c\x49\x44\x41\x54\x88\x18\xc0\x80\x99\xa1\x01\x44\x35\x36\xfe\x6f\x64\x68\x60\x01\xb2\x1a\x1a\x1b\xc0\x22\x0c\x00\x2d\xea\x10\x89\x8f\xfd\x6a\x14\x00\x00\x00\x00\x49\x45\x4e\x44\xae\x42\x60\x82";
// The same picture with a palette (colour type 3), filters in the other order.
const char palettePng[] = "\x89\x50\x4e\x47\x0d\x0a\x1a\x0a\x00\x00\x00\x0d\x49\x48\x44\x52\x00\x00\x00\x04\x00\x00\x00\x05\x08\x03\x00\x00\x00\x55\x73\xbd\xe9\x00\x00\x00\x0f\x50\x4c\x54\x45\x10\x20\x30\xff\x00\x00\x00\xff\x00\x00\x00\xff\x80\x80\x80\x38\x28\x9c\xac\x00\x00\x00\x0e\x49\x44\x41\x54\x78\xda\x63\x61\x60\x60\x64\x60\x06\x11\x4c\x4c\x4c\x40\x50\x2f\xc5\x15\x00\x00\x00\x0e\x49\x44\x41\x54\x8a\x09\xc8\x62\x60\x62\x61\x66\x06\x00\x01\x74\x00\x20\x56\xcf\xad\xd3\x00\x00\x00\x00\x49\x45\x4e\x44\xae\x42\x60\x82";
// 3 x 1 RGBA: 010101 020202 030303, for the east-west wrap.
const char wrapPng[] = "\x89\x50\x4e\x47\x0d\x0a\x1a\x0a\x00\x00\x00\x0d\x49\x48\x44\x52\x00\x00\x00\x03\x00\x00\x00\x01\x08\x06\x00\x00\x00\x1b\xe0\x14\xb4\x00\x00\x00\x11\x49\x44\x41\x54\x78\xda\x63\x64\x64\x64\xfc\x0f\xc4\x0c\x20\x0c\x00\x09\x50\x01\x0a\x20\x78\xa1\x3a\x00\x00\x00\x00\x49\x45\x4e\x44\xae\x42\x60\x82";

std::stringstream asStream(const char* bytes, const size_t size)
{
	return std::stringstream(std::string(bytes, size - 1), std::ios::in | std::ios::binary);
}

std::stringstream colors()
{
	std::stringstream input;
	input << "\xEF\xBB\xBF#############\n";
	input << "#A comment line\n";
	input << "a = 102030\n";
	input << "b = ff0000 # a comment\n";
	input << "c = 00ff00\n";
	input << "d = 0000FF\n";
	input << "e = 808080\n";
	input << "broken = nothex\n";
	return input;
}
} // namespace

TEST(EU5World_LocationMapLoaderTests, colorsCanBeLoaded)
{
	EU5::LocationMapLoader loader;
	auto input = colors();
	loader.loadColors(input);

	EXPECT_EQ(5, loader.getColors().size());
	EXPECT_EQ("a", loader.getColors().at(0x102030));
	EXPECT_EQ("d", loader.getColors().at(0x0000ff));
}

TEST(EU5World_LocationMapLoaderTests, touchingLocationsAreNeighbours)
{
	EU5::LocationMapLoader loader;
	auto colorInput = colors();
	loader.loadColors(colorInput);
	auto image = asStream(rgbPng, sizeof(rgbPng));
	EXPECT_TRUE(loader.loadImage(image, false));

	const auto& neighbours = loader.getNeighbours();
	EXPECT_THAT(neighbours.at("a"), UnorderedElementsAre("b", "c"));
	EXPECT_THAT(neighbours.at("b"), UnorderedElementsAre("a", "c", "d"));
	EXPECT_THAT(neighbours.at("c"), UnorderedElementsAre("a", "b", "d", "e"));
	EXPECT_THAT(neighbours.at("d"), UnorderedElementsAre("b", "c", "e"));
	EXPECT_THAT(neighbours.at("e"), UnorderedElementsAre("c", "d"));
}

TEST(EU5World_LocationMapLoaderTests, palettePicturesCanBeRead)
{
	EU5::LocationMapLoader loader;
	auto colorInput = colors();
	loader.loadColors(colorInput);
	auto image = asStream(palettePng, sizeof(palettePng));
	EXPECT_TRUE(loader.loadImage(image, false));

	const auto& neighbours = loader.getNeighbours();
	EXPECT_THAT(neighbours.at("a"), UnorderedElementsAre("b", "c"));
	EXPECT_THAT(neighbours.at("c"), UnorderedElementsAre("a", "b", "d", "e"));
	EXPECT_THAT(neighbours.at("e"), UnorderedElementsAre("c", "d"));
}

TEST(EU5World_LocationMapLoaderTests, unnamedColorsTouchNothing)
{
	EU5::LocationMapLoader loader;
	std::stringstream colorInput;
	colorInput << "a = 102030\nb = ff0000\nc = 00ff00\nd = 0000ff\n"; // no e
	loader.loadColors(colorInput);
	auto image = asStream(rgbPng, sizeof(rgbPng));
	EXPECT_TRUE(loader.loadImage(image, false));

	EXPECT_THAT(loader.getNeighbours().at("d"), UnorderedElementsAre("b", "c"));
	EXPECT_FALSE(loader.getNeighbours().contains("e"));
}

TEST(EU5World_LocationMapLoaderTests, mapWrapsEastToWestOnlyWhenAsked)
{
	std::stringstream colorInput;
	colorInput << "x = 010101\ny = 020202\nz = 030303\n";

	EU5::LocationMapLoader flat;
	flat.loadColors(colorInput);
	auto image = asStream(wrapPng, sizeof(wrapPng));
	EXPECT_TRUE(flat.loadImage(image, false));
	EXPECT_THAT(flat.getNeighbours().at("x"), ElementsAre("y"));

	colorInput.clear();
	colorInput.seekg(0);
	EU5::LocationMapLoader round;
	round.loadColors(colorInput);
	auto roundImage = asStream(wrapPng, sizeof(wrapPng));
	EXPECT_TRUE(round.loadImage(roundImage, true));
	EXPECT_THAT(round.getNeighbours().at("x"), ElementsAre("y", "z"));
}

TEST(EU5World_LocationMapLoaderTests, brokenPicturesGiveNothing)
{
	EU5::LocationMapLoader loader;
	auto colorInput = colors();
	loader.loadColors(colorInput);

	std::stringstream notPng("GIF89a and so on");
	EXPECT_FALSE(loader.loadImage(notPng, false));

	auto cut = std::string(rgbPng, sizeof(rgbPng) - 1);
	cut.resize(60); // inside the first IDAT chunk
	std::stringstream cutPng(cut, std::ios::in | std::ios::binary);
	EXPECT_FALSE(loader.loadImage(cutPng, false));
	EXPECT_TRUE(loader.getNeighbours().empty());
}

TEST(EU5World_LocationMapLoaderTests, straitsAreNeighbours)
{
	EU5::LocationMapLoader loader;
	std::stringstream input;
	input << "From;To;Type;Through;start_x;start_y;stop_x;stop_y;Comment\r\n";
	input << "messina;reggiocal;sea;strait_messina;8396;5518;8404;5519;xxx\r\n";
	input << "#krk;crikvenica;sea;kvarner_gulf;8359;5959;8363;5964;xxx\r\n";
	input << "broken\r\n";
	loader.loadAdjacencies(input);

	EXPECT_THAT(loader.getNeighbours(), UnorderedElementsAre(Pair("messina", ElementsAre("reggiocal")), Pair("reggiocal", ElementsAre("messina"))));
}
