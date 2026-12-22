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
	"    highp vec4 sampled = vec4(1.0, 1.0, 1.0, texture(text, vec3(texCoords, index)).r);\n"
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
	assert(!mGlyphsGenerated);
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
	assert(!mGlyphsGenerated);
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
	assert(!mGlyphsGenerated);

	// Units are 1/64th of a point; at 72 dpi one point is one pixel
	FT_Set_Char_Size(mFace, std::lround(width * 64.0), std::lround(height * 64.0), 72, 72);
}

//=============================================================================
// Class:			Text
// Function:		GenerateGlyphs
//
// Description:		Generates the set of glyphs.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool Text::GenerateGlyphs()
{
	assert(!RenderWindow::GLHasError());
	assert(!mGlyphsGenerated);// Doing this twice could leak memory via OpenGL

	if (FT_Select_Charmap(mFace, FT_ENCODING_UNICODE))
		return false;

	// First loop renders the glyphs and determines max required image size
	const unsigned int glyphCount(128);
	std::vector<std::vector<GLubyte>> bitmaps(glyphCount * mSubPixelCount);
	mMaxXSize = 0;
	mMaxYSize = 0;
	for (unsigned int c = 0; c < glyphCount; ++c)
	{
		Glyph g;
		g.index = c;
		for (int i = 0; i < mSubPixelCount; ++i)
		{
			if (FT_Load_Char(mFace, c, mLoadFlags))
				return false;

			const FT_GlyphSlot slot(mFace->glyph);
			g.advance = slot->linearHoriAdvance / 65536.0;// Not rounded to nearest pixel
			if (slot->format == FT_GLYPH_FORMAT_OUTLINE)
				FT_Outline_Translate(&slot->outline, i * 64 / mSubPixelCount, 0);// 64 units per pixel
			if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL))
				return false;

			const FT_Bitmap& bitmap(slot->bitmap);
			auto& image(g.images[i]);
			image.xSize = bitmap.width;
			image.ySize = bitmap.rows;
			image.xBearing = slot->bitmap_left;
			image.yBearing = slot->bitmap_top;

			auto& pixels(bitmaps[c * mSubPixelCount + i]);
			for (int row = 0; row < image.ySize; ++row)
				pixels.insert(pixels.end(), bitmap.buffer + row * bitmap.pitch,
					bitmap.buffer + row * bitmap.pitch + image.xSize);

			mMaxXSize = std::max(mMaxXSize, bitmap.width);
			mMaxYSize = std::max(mMaxYSize, bitmap.rows);
		}

		mGlyphs.insert(std::make_pair(static_cast<char>(c), g));
	}

	// Leave an empty border so neighboring images can't affect each other
	++mMaxXSize;
	++mMaxYSize;

	// Second loop arranges the images with one layer for each character
	const unsigned int layerWidth(mMaxXSize * mSubPixelCount);
	std::vector<GLubyte> texture(layerWidth * mMaxYSize * glyphCount, 0);
	for (unsigned int c = 0; c < glyphCount; ++c)
	{
		for (int i = 0; i < mSubPixelCount; ++i)
		{
			const auto& image(mGlyphs[static_cast<char>(c)].images[i]);
			const auto& pixels(bitmaps[c * mSubPixelCount + i]);
			for (int row = 0; row < image.ySize; ++row)
				std::copy_n(pixels.begin() + row * image.xSize, image.xSize,
					texture.begin() + (c * mMaxYSize + row) * layerWidth + i * mMaxXSize);
		}
	}

	glGenTextures(1, &mTextureId);
	glBindTexture(GL_TEXTURE_2D_ARRAY, mTextureId);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RED, layerWidth, mMaxYSize, glyphCount,
		0, GL_RED, GL_UNSIGNED_BYTE, texture.data());

	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0);

	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	mGlyphsGenerated = true;

	assert(!RenderWindow::GLHasError());
	return true;
}

//=============================================================================
// Class:			Text
// Function:		GetAdvance
//
// Description:		Gets the distance from the start of the specified character
//					to the start of the next one.  Does not use OpenGL.
//
// Input Arguments:
//		c	= const char&
//
// Output Arguments:
//		None
//
// Return Value:
//		double
//
//=============================================================================
double Text::GetAdvance(const char& c) const
{
	const auto glyph(mGlyphs.find(c));
	if (glyph != mGlyphs.end())
		return glyph->second.advance * mScale;

	// Only ASCII characters are supported
	if (mGlyphsGenerated || !mFace || static_cast<unsigned char>(c) > 127
		|| FT_Load_Char(mFace, c, mLoadFlags))
		return 0.0;

	return mFace->glyph->linearHoriAdvance / 65536.0 * mScale;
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
	if (mBufferVector.size() > 0)
		return AssembleBuffers();

	Primitive::BufferInfo bufferInfo(BuildLocalText());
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

	for (const auto& c : s)
	{
		const auto glyphIt(mGlyphs.find(c));
		if (glyphIt == mGlyphs.end())
			continue;

		const auto& image(glyphIt->second.images[0]);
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
	for (const auto& c : s)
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
	if (!mGlyphsGenerated)
	{
		if (!GenerateGlyphs())
			mIsOK = false;
	}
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
	SetText(text);
	mBufferVector.push_back(BuildLocalText());
}

//=============================================================================
// Class:			Text
// Function:		AssembleBuffers
//
// Description:		Assembles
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
Primitive::BufferInfo Text::AssembleBuffers()
{
	Primitive::BufferInfo bufferInfo;

	for (const auto& buffer : mBufferVector)
	{
		bufferInfo.indexBuffer.insert(bufferInfo.indexBuffer.end(),
			buffer.indexBuffer.begin(),
			buffer.indexBuffer.end());
		bufferInfo.vertexBuffer.insert(bufferInfo.vertexBuffer.end(),
			buffer.vertexBuffer.begin(),
			buffer.vertexBuffer.end());
		bufferInfo.vertexCount += buffer.vertexCount;
	}

	ConfigureVertexArray(bufferInfo);
	mBufferVector.clear();

	return bufferInfo;
}

//=============================================================================
// Class:			Text
// Function:		BuildLocalText
//
// Description:		Allocates buffers and populates local (CPU-side) memory
//					to render text.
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
Primitive::BufferInfo Text::BuildLocalText()
{
	DoInternalInitialization();
	mRenderer.InitializePrimitiveType(*this);

	assert(sizeof(GLfloat) == sizeof(float));
	assert(sizeof(GLuint) == sizeof(unsigned int));

	Primitive::BufferInfo bufferInfo;
	bufferInfo.vertexCount = 6 * mText.length();
	bufferInfo.vertexBuffer.resize(bufferInfo.vertexCount * 4);
	bufferInfo.indexBuffer.resize(bufferInfo.vertexCount);

	double xStart(mX);

	unsigned int i(0), texI(0);
	for (const auto &c : mText)
	{
		const Glyph& g(mGlyphs[c]);

		// Align each image with the pixels of the window, then choose the image
		// which accounts for the remaining fraction of a pixel
		double x(xStart);
		double y(mY);
		int subPixel(0);
		if (mScale == 1.0)
		{
			const double position(floor(xStart * mSubPixelCount + 0.5));
			x = floor(position / mSubPixelCount);
			y = floor(mY + 0.5);
			subPixel = static_cast<int>(position - x * mSubPixelCount);
		}

		const auto& image(g.images[subPixel]);
		const GLfloat xpos = x + image.xBearing * mScale;
		const GLfloat ypos = y - (image.ySize - image.yBearing) * mScale;

		const GLfloat w = image.xSize * mScale;
		const GLfloat h = image.ySize * mScale;

		const float texLeft(static_cast<float>(subPixel) / mSubPixelCount);
		const float texRight(texLeft + static_cast<float>(image.xSize) / (mMaxXSize * mSubPixelCount));
		const float texBottom(static_cast<float>(image.ySize) / mMaxYSize);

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

	return bufferInfo;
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
