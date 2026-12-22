/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  text.cpp
// Date:  5/12/2016
// Auth:  K. Loux
// Desc:  Helper object for building BufferInfo objects for text rendering.

// Standard C++ headers
#include <cassert>
#include <algorithm>
#include <cmath>
#include <vector>

// GLEW headers
#include <GL/glew.h>

// Local headers
#include "lp2d/renderer/text.h"
#include "lp2d/renderer/renderWindow.h"

// Freetype headers
#include FT_MODULE_H
#include FT_OUTLINE_H

namespace LibPlot2D
{

//=============================================================================
// Class:			Text
// Function:		Constant declarations
//
// Description:		Constant declarations for Text class.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
GLint Text::mVertexLocation;
GLint Text::mIndexLocation;
FT_Library Text::mFt;
unsigned int Text::mFtReferenceCount(0);

// Adjusts shapes to align with rows of pixels but leaves horizontal spacing alone
const int Text::mLoadFlags(FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_LIGHT);

const std::string Text::mTextColorName("textColor");
const std::string Text::mVertexName("vertex");
const std::string Text::mTextureIndexName("texIndex");

//=============================================================================
// Class:			Text
// Function:		mVertexShader
//
// Description:		Text vertex shader.
//
// Input Arguments:
//		0	= vertex
//		1	= texIndex
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
const std::string Text::mVertexShader(
	"#version 400\n"
	"\n"
	"uniform mat4 projectionMatrix;\n"
	"uniform mat4 modelviewMatrix;\n"
	"\n"
	"layout(location = 0) in vec4 vertex;// <vec2 pos, vec2 tex>\n"
	"layout(location = 1) in uint texIndex;\n"
	"\n"
	"out vec2 texCoords;\n"
	"flat out uint index;\n"
	"\n"
	"void main()\n"
	"{\n"
	"    gl_Position = projectionMatrix * modelviewMatrix * vec4(vertex.xy, 0.0, 1.0);\n"
	"    texCoords = vertex.zw;\n"
	"    index = texIndex;\n"
	"}\n"
);

//=============================================================================
// Class:			Text
// Function:		mFragmentShader
//
// Description:		Text fragment shader.
//
// Input Arguments:
//		0	= texCoords
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
const std::string Text::mFragmentShader(
	"#version 400\n"
	"\n"
	"uniform sampler2DArray text;\n"
	"uniform vec3 textColor;\n"
	"\n"
	"in vec2 texCoords;\n"
	"flat in uint index;\n"
	"\n"
	"out vec4 color;\n"
	"\n"
	"void main()\n"
	"{\n"
	"    highp vec4 sampled = vec4(1.0, 1.0, 1.0, texture(text, vec3(texCoords / textureSize(text, 0).xy, index)).r);\n"
	"    color = vec4(textColor, 1.0) * sampled;\n"
	"}\n"
);

//=============================================================================
// Class:			Text
// Function:		Text
//
// Description:		Constructor for Text object.
//
// Input Arguments:
//		renderer	= RenderWindow&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
Text::Text(RenderWindow& renderer) : mRenderer(renderer)
{
	SetOrientation(0.0);
	Initialize();
}

//=============================================================================
// Class:			Text
// Function:		~Text
//
// Description:		Destructor for Text object.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
Text::~Text()
{
	FreeFTResources();

	if (glIsTexture(mTextureId))
		glDeleteTextures(1, &mTextureId);
}

//=============================================================================
// Class:			Text
// Function:		Initialize
//
// Description:		Initializes the Freetype back-end of this object.  Must
//					be called prior to any other post-creation method.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::Initialize()
{
	assert(!mInitialized);
	assert(mIsOK);

	if (mFtReferenceCount == 0)
	{
		if (FT_Init_FreeType(&mFt))
			mIsOK = false;
	}

	++mFtReferenceCount;
}

//=============================================================================
// Class:			Text
// Function:		SetFace
//
// Description:		Initializes the Freetype back-end of this object.  Must
//					be called prior to any other post-creation method.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
bool Text::SetFace(const std::string& fontFileName)
{
	assert(!mInitialized);
	if (FT_New_Face(mFt, fontFileName.c_str(), 0, &mFace))
		return false;

	return true;
}

//=============================================================================
// Class:			Text
// Function:		SetSize
//
// Description:		Sets the width and height to use for the font.  Width is
//					calculated to maintain proper aspect ratio.
//
// Input Arguments:
//		height	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::SetSize(const double& height)
{
	SetSize(0, height);
}

//=============================================================================
// Class:			Text
// Function:		SetSize
//
// Description:		Sets the width and height to use for the font.
//
// Input Arguments:
//		width	= const double&
//		height	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::SetSize(const double& width, const double& height)
{
	assert(!mInitialized);

	// Units are 1/64th of a point; at 72 dpi one point is one pixel
	FT_Set_Char_Size(mFace, std::lround(width * 64.0), std::lround(height * 64.0), 72, 72);
}

//=============================================================================
// Class:			Text
// Function:		GetGlyph
//
// Description:		Gets the glyph for the specified character, rendering it the
//					first time it is required.  Does not use OpenGL.
//
// Input Arguments:
//		c	= const char32_t&
//
// Output Arguments:
//		None
//
// Return Value:
//		const Glyph&
//
//=============================================================================
const Text::Glyph& Text::GetGlyph(const char32_t& c)
{
	const auto existing(mGlyphs.find(c));
	if (existing != mGlyphs.end())
		return existing->second;

	Glyph& g(mGlyphs[c]);// Remains empty if the character cannot be rendered
	if (mBitmaps.size() >= mMaxGlyphCount * mSubPixelCount)
		return g;

	std::vector<std::vector<GLubyte>> bitmaps(mSubPixelCount);
	Glyph rendered;
	for (int i = 0; i < mSubPixelCount; ++i)
	{
		if (FT_Load_Char(mFace, c, mLoadFlags))
			return g;

		const FT_GlyphSlot slot(mFace->glyph);
		rendered.advance = slot->linearHoriAdvance / 65536.0;// Not rounded to nearest pixel
		if (slot->format == FT_GLYPH_FORMAT_OUTLINE)
			FT_Outline_Translate(&slot->outline, i * 64 / mSubPixelCount, 0);// 64 units per pixel
		if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL))
			return g;

		const FT_Bitmap& bitmap(slot->bitmap);
		auto& image(rendered.images[i]);
		image.xSize = bitmap.width;
		image.ySize = bitmap.rows;
		image.xBearing = slot->bitmap_left;
		image.yBearing = slot->bitmap_top;

		for (int row = 0; row < image.ySize; ++row)
			bitmaps[i].insert(bitmaps[i].end(), bitmap.buffer + row * bitmap.pitch,
				bitmap.buffer + row * bitmap.pitch + image.xSize);

		// Leave an empty border so neighboring images can't affect each other
		mMaxXSize = std::max(mMaxXSize, bitmap.width + 1);
		mMaxYSize = std::max(mMaxYSize, bitmap.rows + 1);
	}

	rendered.index = mBitmaps.size() / mSubPixelCount;
	mBitmaps.insert(mBitmaps.end(), bitmaps.begin(), bitmaps.end());
	mTextureModified = true;

	g = rendered;
	return g;
}

//=============================================================================
// Class:			Text
// Function:		UpdateTexture
//
// Description:		Sends the glyph images to OpenGL, if any were added since
//					the last call.  Each character is one layer of the texture.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::UpdateTexture()
{
	if (!mTextureModified)
		return;

	assert(!RenderWindow::GLHasError());

	const unsigned int layerWidth(mMaxXSize * mSubPixelCount);
	const unsigned int layerCount(mBitmaps.size() / mSubPixelCount);
	std::vector<GLubyte> texture(layerWidth * mMaxYSize * layerCount, 0);
	for (const auto& glyph : mGlyphs)
	{
		const Glyph& g(glyph.second);
		for (int i = 0; i < mSubPixelCount; ++i)
		{
			const auto& image(g.images[i]);
			if (image.xSize == 0)
				continue;

			const auto& pixels(mBitmaps[g.index * mSubPixelCount + i]);
			for (int row = 0; row < image.ySize; ++row)
				std::copy_n(pixels.begin() + row * image.xSize, image.xSize,
					texture.begin() + (g.index * mMaxYSize + row) * layerWidth + i * mMaxXSize);
		}
	}

	if (!glIsTexture(mTextureId))
		glGenTextures(1, &mTextureId);
	glBindTexture(GL_TEXTURE_2D_ARRAY, mTextureId);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RED, layerWidth, mMaxYSize, layerCount,
		0, GL_RED, GL_UNSIGNED_BYTE, texture.data());

	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0);

	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	mTextureModified = false;

	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			Text
// Function:		GetAdvance
//
// Description:		Gets the distance from the start of the specified character
//					to the start of the next one.  Does not use OpenGL.
//
// Input Arguments:
//		c	= const char32_t&
//
// Output Arguments:
//		None
//
// Return Value:
//		double
//
//=============================================================================
double Text::GetAdvance(const char32_t& c) const
{
	const auto glyph(mGlyphs.find(c));
	if (glyph != mGlyphs.end())
		return glyph->second.advance * mScale;

	if (!mFace || FT_Load_Char(mFace, c, mLoadFlags))
		return 0.0;

	return mFace->glyph->linearHoriAdvance / 65536.0 * mScale;
}

//=============================================================================
// Class:			Text
// Function:		DecodeUTF8
//
// Description:		Converts UTF-8 text to a list of characters.  Any bytes that
//					are not valid UTF-8 are assumed to be Latin-1 characters.
//
// Input Arguments:
//		s	= const std::string&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::u32string
//
//=============================================================================
std::u32string Text::DecodeUTF8(const std::string& s)
{
	std::u32string decoded;
	for (size_t i = 0; i < s.length(); ++i)
	{
		const unsigned char first(s[i]);
		unsigned int extraBytes(0);
		if (first >= 0xC2 && first <= 0xDF)
			extraBytes = 1;
		else if (first >= 0xE0 && first <= 0xEF)
			extraBytes = 2;
		else if (first >= 0xF0 && first <= 0xF4)
			extraBytes = 3;

		char32_t c(first);
		if (extraBytes > 0 && i + extraBytes < s.length())
		{
			char32_t multiByte(first & (0x3F >> extraBytes));
			unsigned int j;
			for (j = 1; j <= extraBytes; ++j)
			{
				const unsigned char next(s[i + j]);
				if ((next & 0xC0) != 0x80)
					break;
				multiByte = (multiByte << 6) | (next & 0x3F);
			}

			if (j > extraBytes)
			{
				c = multiByte;
				i += extraBytes;
			}
		}

		decoded.push_back(c);
	}

	return decoded;
}

//=============================================================================
// Class:			Text
// Function:		FreeFTResources
//
// Description:		Frees previously allocated Freetype resources (with
//					reference counting).
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::FreeFTResources()
{
	FT_Done_Face(mFace);

	assert(mFtReferenceCount > 0);
	--mFtReferenceCount;
	if (mFtReferenceCount == 0)
		FT_Done_FreeType(mFt);
}

//=============================================================================
// Class:			Text
// Function:		BuildText
//
// Description:		Generates the vertex buffer information for this object.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		Primitive::BufferInfo
//
//=============================================================================
Primitive::BufferInfo Text::BuildText()
{
	if (mPendingText.empty())
		AppendText(mText);

	// Rendering all of the glyphs first ensures that the size and arrangement
	// of the texture won't change while building the buffer
	DoInternalInitialization();
	mRenderer.InitializePrimitiveType(*this);
	if (mIsOK)
	{
		for (const auto& pending : mPendingText)
		{
			for (const auto& c : pending.text)
				GetGlyph(c);
		}
		UpdateTexture();
	}

	Primitive::BufferInfo bufferInfo;
	if (mIsOK)
	{
		for (const auto& pending : mPendingText)
			AddToBuffer(pending, bufferInfo);
	}

	mPendingText.clear();
	ConfigureVertexArray(bufferInfo);

	return bufferInfo;
}

//=============================================================================
// Class:			Text
// Function:		BuildText
//
// Description:		Generates the vertex buffer information for this object.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::RenderBufferedGlyph(const unsigned int& vertexCount)
{
	assert(vertexCount > 0);

	mRenderer.UseProgram(mRenderer.GetPrimitiveTypeProgram<Text>());

	// TODO:  Really, we don't want to access state here that isn't contained within BufferInfo
	// Are we making an exception for color and orientation?  Assume that this object will
	// be used only to render text having the same color and orientation (and size?).
	// Maybe put some assertions in the Set() methods then to ensure it hasn't yet been initialized?
	glUniform3f(mRenderer.GetActiveProgramInfo().uniformLocations.find(mTextColorName)->second, mColor.GetRed(), mColor.GetGreen(), mColor.GetBlue());
	RenderWindow::SendUniformMatrix(mModelview, mRenderer.GetActiveProgramInfo().uniformLocations.find(RenderWindow::mModelviewName)->second);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, mTextureId);

	glDrawArrays(GL_TRIANGLES, 0, vertexCount);

	mRenderer.UseDefaultProgram();
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			Text
// Function:		GetBoundingBox
//
// Description:		Returns the bounding box for the specified text string
//					given this object's font and size settings.
//
// Input Arguments:
//		s	= const std::string&
//
// Output Arguments:
//		None
//
// Return Value:
//		Bounding Box
//
//=============================================================================
Text::BoundingBox Text::GetBoundingBox(const std::string& s)
{
	DoInternalInitialization();
	mRenderer.InitializePrimitiveType(*this);

	BoundingBox b;
	b.xLeft = 0;
	b.xRight = 0;
	b.yUp = 0;
	b.yDown = 0;

	if (!mIsOK)
		return b;

	for (const auto& c : DecodeUTF8(s))
	{
		const auto& image(GetGlyph(c).images[0]);
		b.yUp = std::max(b.yUp, image.yBearing);
		b.yDown = std::min(b.yDown, image.yBearing - image.ySize);
	}

	b.xRight = static_cast<int>(std::lround(GetWidth(s)));
	b.yUp *= mScale;
	b.yDown *= mScale;

	return b;
}

//=============================================================================
// Class:			Text
// Function:		GetWidth
//
// Description:		Computes the width of the specified string without using
//					OpenGL.
//
// Input Arguments:
//		s	= const std::string&
//
// Output Arguments:
//		None
//
// Return Value:
//		double
//
//=============================================================================
double Text::GetWidth(const std::string& s) const
{
	double width(0.0);
	for (const auto& c : DecodeUTF8(s))
		width += GetAdvance(c);

	return width;
}

//=============================================================================
// Class:			Text
// Function:		DoInternalInitialization
//
// Description:		Performs necessary static-state initialization.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::DoInternalInitialization()
{
	if (mInitialized)
		return;

	if (!mFace || FT_Select_Charmap(mFace, FT_ENCODING_UNICODE))
		mIsOK = false;

	mInitialized = true;
}

//=============================================================================
// Class:			Text
// Function:		DoGLInitialization
//
// Description:		Performs necessary context-state initialization.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		GLuint
//
//=============================================================================
GLuint Text::DoGLInitialization()
{
	std::vector<GLuint> shaderList;
	shaderList.push_back(mRenderer.CreateShader(GL_VERTEX_SHADER, mVertexShader));
	shaderList.push_back(mRenderer.CreateShader(GL_FRAGMENT_SHADER, mFragmentShader));

	RenderWindow::ShaderInfo s;
	s.programId = mRenderer.CreateProgram(shaderList);
	s.needsModelview = false;
	s.needsProjection = true;
	s.uniformLocations[RenderWindow::mProjectionName] = glGetUniformLocation(s.programId, RenderWindow::mProjectionName.c_str());
	s.uniformLocations[RenderWindow::mModelviewName] = glGetUniformLocation(s.programId, RenderWindow::mModelviewName.c_str());
	s.uniformLocations[mTextColorName] = glGetUniformLocation(s.programId, mTextColorName.c_str());

	assert(!RenderWindow::GLHasError());

	mVertexLocation = glGetAttribLocation(s.programId, mVertexName.c_str());
	mIndexLocation = glGetAttribLocation(s.programId, mTextureIndexName.c_str());

	assert(!RenderWindow::GLHasError());

	s.attributeLocations[mVertexName] = mVertexLocation;
	s.attributeLocations[mTextureIndexName] = mIndexLocation;

	return mRenderer.AddShader(s);
}

//=============================================================================
// Class:			Text
// Function:		SetOrientation
//
// Description:		Alters the mModelview matrix according to the text rotation
///					angle.
//
// Input Arguments:
//		angle	= const double& [rad]
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::SetOrientation(const double& angle)
{
	mModelview.setIdentity();
	mRenderer.Rotate(mModelview, angle, Eigen::Vector3d(0.0, 0.0, 1.0));
}

//=============================================================================
// Class:			Text
// Function:		AppendText
//
// Description:		Appends text to the render buffer.  Use this instead of
//					SetText() when multiple text values must be rendered with
//					different positions, scales, etc.  Text will be rendered
//					with current settings (i.e. this must be the last call
//					for this string in the update loop).
//
// Input Arguments:
//		text	= const std::string&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void Text::AppendText(const std::string& text)
{
	mPendingText.push_back(PositionedText{ DecodeUTF8(text), mX, mY });
}

//=============================================================================
// Class:			Text
// Function:		AddToBuffer
//
// Description:		Adds the vertices for the specified text to the buffer.
//
// Input Arguments:
//		text	= const PositionedText&
//
// Output Arguments:
//		bufferInfo	= Primitive::BufferInfo&
//
// Return Value:
//		None
//
//=============================================================================
void Text::AddToBuffer(const PositionedText& text, Primitive::BufferInfo& bufferInfo)
{
	assert(sizeof(GLfloat) == sizeof(float));
	assert(sizeof(GLuint) == sizeof(unsigned int));

	unsigned int i(bufferInfo.vertexBuffer.size()), texI(bufferInfo.indexBuffer.size());
	bufferInfo.vertexCount += 6 * text.text.length();
	bufferInfo.vertexBuffer.resize(bufferInfo.vertexCount * 4);
	bufferInfo.indexBuffer.resize(bufferInfo.vertexCount);

	double xStart(text.x);
	for (const auto &c : text.text)
	{
		const Glyph& g(GetGlyph(c));

		// Align each image with the pixels of the window, then choose the image
		// which accounts for the remaining fraction of a pixel
		double x(xStart);
		double y(text.y);
		int subPixel(0);
		if (mScale == 1.0)
		{
			const double position(floor(xStart * mSubPixelCount + 0.5));
			x = floor(position / mSubPixelCount);
			y = floor(text.y + 0.5);
			subPixel = static_cast<int>(position - x * mSubPixelCount);
		}

		const auto& image(g.images[subPixel]);
		const GLfloat xpos = x + image.xBearing * mScale;
		const GLfloat ypos = y - (image.ySize - image.yBearing) * mScale;

		const GLfloat w = image.xSize * mScale;
		const GLfloat h = image.ySize * mScale;

		// Texture coordinates have units of pixels
		const float texLeft(static_cast<float>(subPixel * mMaxXSize));
		const float texRight(texLeft + static_cast<float>(image.xSize));
		const float texBottom(static_cast<float>(image.ySize));

		bufferInfo.indexBuffer[texI++] = g.index;
		bufferInfo.indexBuffer[texI++] = g.index;
		bufferInfo.indexBuffer[texI++] = g.index;
		bufferInfo.indexBuffer[texI++] = g.index;
		bufferInfo.indexBuffer[texI++] = g.index;
		bufferInfo.indexBuffer[texI++] = g.index;

		bufferInfo.vertexBuffer[i++] = xpos;
		bufferInfo.vertexBuffer[i++] = ypos;
		bufferInfo.vertexBuffer[i++] = texLeft;
		bufferInfo.vertexBuffer[i++] = texBottom;

		bufferInfo.vertexBuffer[i++] = xpos;
		bufferInfo.vertexBuffer[i++] = ypos + h;
		bufferInfo.vertexBuffer[i++] = texLeft;
		bufferInfo.vertexBuffer[i++] = 0.0;

		bufferInfo.vertexBuffer[i++] = xpos + w;
		bufferInfo.vertexBuffer[i++] = ypos + h;
		bufferInfo.vertexBuffer[i++] = texRight;
		bufferInfo.vertexBuffer[i++] = 0.0;

		bufferInfo.vertexBuffer[i++] = xpos + w;
		bufferInfo.vertexBuffer[i++] = ypos + h;
		bufferInfo.vertexBuffer[i++] = texRight;
		bufferInfo.vertexBuffer[i++] = 0.0;

		bufferInfo.vertexBuffer[i++] = xpos + w;
		bufferInfo.vertexBuffer[i++] = ypos;
		bufferInfo.vertexBuffer[i++] = texRight;
		bufferInfo.vertexBuffer[i++] = texBottom;

		bufferInfo.vertexBuffer[i++] = xpos;
		bufferInfo.vertexBuffer[i++] = ypos;
		bufferInfo.vertexBuffer[i++] = texLeft;
		bufferInfo.vertexBuffer[i++] = texBottom;

		xStart += g.advance * mScale;
	}
}

//=============================================================================
// Class:			Text
// Function:		ConfigureVertexArray
//
// Description:		Handles configuration of OpenGL vertex array object.
//
// Input Arguments:
//		bufferInfo	= Primitive::BufferInfo&
//
// Output Arguments:
//		None
//
// Return Value:
//		Primitive::BufferInfo
//
//=============================================================================
void Text::ConfigureVertexArray(Primitive::BufferInfo& bufferInfo) const
{
	bufferInfo.GetOpenGLIndices(true);
	glBindVertexArray(bufferInfo.GetVertexArrayIndex());

	glBindBuffer(GL_ARRAY_BUFFER, bufferInfo.GetVertexBufferIndex());
    glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * bufferInfo.vertexBuffer.size(),
		bufferInfo.vertexBuffer.data(), GL_DYNAMIC_DRAW);

	glEnableVertexAttribArray(mVertexLocation);
	glVertexAttribPointer(mVertexLocation, 4, GL_FLOAT, GL_FALSE, 0, 0);

	glBindBuffer(GL_ARRAY_BUFFER, bufferInfo.GetIndexBufferIndex());
	glBufferData(GL_ARRAY_BUFFER, sizeof(GLuint) * bufferInfo.indexBuffer.size(),
		bufferInfo.indexBuffer.data(), GL_DYNAMIC_DRAW);

	glEnableVertexAttribArray(mIndexLocation);
	glVertexAttribIPointer(mIndexLocation, 1, GL_UNSIGNED_INT, 0, 0);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

}// namespace LibPlot2D
