/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  curveDrawer.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Draws anti-aliased curves and markers.

// Standard C++ headers
#include <cassert>
#include <vector>

// GLEW headers
#include <GL/glew.h>

// Local headers
#include "lp2d/renderer/curveDrawer.h"
#include "lp2d/renderer/renderWindow.h"

namespace LibPlot2D
{

//=============================================================================
// Class:			CurveDrawer
// Function:		Constant declarations
//
// Description:		Constant declarations for CurveDrawer class.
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
// Buffered values are normalized to +/-1, so this can't be confused with real data
const float CurveDrawer::mInvalidPoint(8.0f);

const std::string CurveDrawer::mTransformName("transform");
const std::string CurveDrawer::mHalfWidthName("halfWidth");
const std::string CurveDrawer::mMarkersName("markers");
const std::string CurveDrawer::mColorName("color");
const std::string CurveDrawer::mCoverageName("coverage");

//=============================================================================
// Class:			CurveDrawer
// Function:		mCoverageVertexShader
//
// Description:		Vertex shader for computing coverage.  Expands each segment
//					to a rectangle which is large enough to contain the smoothed
//					edges and round ends.
//
// Input Arguments:
//		0	= start of segment
//		1	= end of segment
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
const std::string CurveDrawer::mCoverageVertexShader(
	"#version 400\n"
	"\n"
	"uniform mat4 projectionMatrix;\n"
	"uniform vec4 transform;// xy = scale, zw = offset\n"
	"uniform float halfWidth;\n"
	"uniform bool markers;\n"
	"\n"
	"layout(location = 0) in vec2 start;\n"
	"layout(location = 1) in vec2 end;\n"
	"\n"
	"out vec2 local;// Position along and across the segment\n"
	"flat out float segmentLength;\n"
	"\n"
	"void main()\n"
	"{\n"
	"    local = vec2(0.0);\n"
	"    segmentLength = 0.0;\n"
	"    if (start.x > 4.0 || (!markers && end.x > 4.0))\n"
	"    {\n"
	"        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);// Outside of the view\n"
	"        return;\n"
	"    }\n"
	"\n"
	"    vec2 a = start * transform.xy + transform.zw;\n"
	"    vec2 b = markers ? a : end * transform.xy + transform.zw;\n"
	"    vec2 direction = vec2(1.0, 0.0);\n"
	"    segmentLength = distance(a, b);\n"
	"    if (segmentLength > 0.0)\n"
	"        direction = (b - a) / segmentLength;\n"
	"\n"
	"    float extent = halfWidth + 1.0;\n"
	"    float across = (gl_VertexID & 1) == 0 ? -extent : extent;\n"
	"    bool atEnd = gl_VertexID > 1;\n"
	"    local = vec2(atEnd ? segmentLength + extent : -extent, across);\n"
	"    vec2 position = (atEnd ? b + direction * extent : a - direction * extent)\n"
	"        + vec2(-direction.y, direction.x) * across;\n"
	"    gl_Position = projectionMatrix * vec4(position, 0.0, 1.0);\n"
	"}\n"
);

//=============================================================================
// Class:			CurveDrawer
// Function:		mCoverageFragmentShader
//
// Description:		Fragment shader for computing coverage.  A pixel is treated
//					as being one unit wide in the direction of the nearest edge.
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
const std::string CurveDrawer::mCoverageFragmentShader(
	"#version 400\n"
	"\n"
	"uniform float halfWidth;\n"
	"uniform bool markers;\n"
	"\n"
	"in vec2 local;\n"
	"flat in float segmentLength;\n"
	"\n"
	"out float coverage;\n"
	"\n"
	"float GetCoverage(float offset)\n"
	"{\n"
	"    return max(min(offset + 0.5, halfWidth) - max(offset - 0.5, -halfWidth), 0.0);\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"    if (markers)\n"
	"        coverage = GetCoverage(local.x) * GetCoverage(local.y);\n"
	"    else\n"
	"        coverage = GetCoverage(length(vec2(local.x - clamp(local.x, 0.0, segmentLength), local.y)));\n"
	"}\n"
);

//=============================================================================
// Class:			CurveDrawer
// Function:		mBlendVertexShader
//
// Description:		Vertex shader for blending with the scene.  Generates one
//					triangle which covers the entire window.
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
const std::string CurveDrawer::mBlendVertexShader(
	"#version 400\n"
	"\n"
	"void main()\n"
	"{\n"
	"    gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);\n"
	"}\n"
);

//=============================================================================
// Class:			CurveDrawer
// Function:		mBlendFragmentShader
//
// Description:		Fragment shader for blending with the scene.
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
const std::string CurveDrawer::mBlendFragmentShader(
	"#version 400\n"
	"\n"
	"uniform vec4 color;\n"
	"uniform sampler2D coverage;\n"
	"\n"
	"out vec4 outputColor;\n"
	"\n"
	"void main()\n"
	"{\n"
	"    outputColor = vec4(color.rgb, color.a * texelFetch(coverage, ivec2(gl_FragCoord.xy), 0).r);\n"
	"}\n"
);

//=============================================================================
// Class:			CurveDrawer
// Function:		CurveDrawer
//
// Description:		Constructor for CurveDrawer class.
//
// Input Arguments:
//		renderWindow	= RenderWindow&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
CurveDrawer::CurveDrawer(RenderWindow& renderWindow) : mRenderWindow(renderWindow)
{
}

//=============================================================================
// Class:			CurveDrawer
// Function:		Initialize
//
// Description:		Builds the shaders and creates the off-screen buffer.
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
void CurveDrawer::Initialize()
{
	if (mInitialized)
		return;

	RenderWindow::ShaderInfo coverage;
	coverage.programId = mRenderWindow.CreateProgram({
		mRenderWindow.CreateShader(GL_VERTEX_SHADER, mCoverageVertexShader),
		mRenderWindow.CreateShader(GL_FRAGMENT_SHADER, mCoverageFragmentShader)});
	coverage.needsModelview = false;
	coverage.needsProjection = true;
	for (const auto& name : {RenderWindow::mProjectionName, mTransformName, mHalfWidthName, mMarkersName})
		coverage.uniformLocations[name] = glGetUniformLocation(coverage.programId, name.c_str());
	mCoverageProgram = mRenderWindow.AddShader(coverage);

	RenderWindow::ShaderInfo blend;
	blend.programId = mRenderWindow.CreateProgram({
		mRenderWindow.CreateShader(GL_VERTEX_SHADER, mBlendVertexShader),
		mRenderWindow.CreateShader(GL_FRAGMENT_SHADER, mBlendFragmentShader)});
	blend.needsModelview = false;
	blend.needsProjection = false;
	for (const auto& name : {mColorName, mCoverageName})
		blend.uniformLocations[name] = glGetUniformLocation(blend.programId, name.c_str());
	mBlendProgram = mRenderWindow.AddShader(blend);

	glGenFramebuffers(1, &mFrameBuffer);
	glGenTextures(1, &mTexture);
	glGenVertexArrays(1, &mEmptyVertexArray);

	mInitialized = true;
	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			CurveDrawer
// Function:		UpdateBufferSize
//
// Description:		Ensures the off-screen buffer is the same size as the window.
//					The off-screen buffer must be bound.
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
void CurveDrawer::UpdateBufferSize()
{
	int width, height;
	mRenderWindow.GetClientSize(&width, &height);
	if (width == mWidth && height == mHeight)
		return;

	mWidth = width;
	mHeight = height;

	glBindTexture(GL_TEXTURE_2D, mTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, mWidth, mHeight, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glBindTexture(GL_TEXTURE_2D, 0);

	glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mTexture, 0);
	assert(glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			CurveDrawer
// Function:		Begin
//
// Description:		Prepares to draw a curve.
//
// Input Arguments:
//		area	= const Area&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CurveDrawer::Begin(const Area& area)
{
	Initialize();

	// The window's own buffer isn't necessarily buffer zero on all platforms
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &mSceneFrameBuffer);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mFrameBuffer);
	UpdateBufferSize();

	glScissor(area.left, area.bottom, area.width, area.height);
	glEnable(GL_SCISSOR_TEST);

	const GLfloat empty[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	glClearBufferfv(GL_COLOR, 0, empty);

	glEnable(GL_BLEND);
	glBlendEquation(GL_MAX);
}

//=============================================================================
// Class:			CurveDrawer
// Function:		SetSegmentLayout
//
// Description:		Describes the layout of the bound vertex buffer.
//
// Input Arguments:
//		stride	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CurveDrawer::SetSegmentLayout(const unsigned int& stride)
{
	for (GLuint i = 0; i < 2; ++i)
	{
		glEnableVertexAttribArray(i);
		glVertexAttribPointer(i, 2, GL_FLOAT, GL_FALSE, stride,
			reinterpret_cast<const void*>(2 * sizeof(GLfloat) * i));
		glVertexAttribDivisor(i, 1);
	}
}

//=============================================================================
// Class:			CurveDrawer
// Function:		DrawSegments
//
// Description:		Draws line segments with round ends.
//
// Input Arguments:
//		vertexArray	= const unsigned int&
//		count		= const unsigned int&
//		transform	= const Transform&
//		width		= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CurveDrawer::DrawSegments(const unsigned int& vertexArray,
	const unsigned int& count, const Transform& transform, const double& width)
{
	Draw(vertexArray, count, transform, 0.5 * width, false);
}

//=============================================================================
// Class:			CurveDrawer
// Function:		DrawMarkers
//
// Description:		Draws a square marker at the start of each segment.
//
// Input Arguments:
//		vertexArray	= const unsigned int&
//		count		= const unsigned int&
//		transform	= const Transform&
//		size		= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CurveDrawer::DrawMarkers(const unsigned int& vertexArray,
	const unsigned int& count, const Transform& transform, const double& size)
{
	Draw(vertexArray, count, transform, 0.5 * size, true);
}

//=============================================================================
// Class:			CurveDrawer
// Function:		Draw
//
// Description:		Writes the coverage of segments or markers to the off-screen
//					buffer.
//
// Input Arguments:
//		vertexArray	= const unsigned int&
//		count		= const unsigned int&
//		transform	= const Transform&
//		halfWidth	= const double&
//		markers		= const bool&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CurveDrawer::Draw(const unsigned int& vertexArray, const unsigned int& count,
	const Transform& transform, const double& halfWidth, const bool& markers)
{
	mRenderWindow.UseProgram(mCoverageProgram);
	const auto& locations(mRenderWindow.GetActiveProgramInfo().uniformLocations);
	glUniform4f(locations.at(mTransformName), transform.xScale, transform.yScale,
		transform.xOffset, transform.yOffset);
	glUniform1f(locations.at(mHalfWidthName), static_cast<float>(halfWidth));
	glUniform1i(locations.at(mMarkersName), markers ? 1 : 0);

	glBindVertexArray(vertexArray);
	glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
	glBindVertexArray(0);
}

//=============================================================================
// Class:			CurveDrawer
// Function:		End
//
// Description:		Blends the curve with the scene.
//
// Input Arguments:
//		color	= const Color&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CurveDrawer::End(const Color& color)
{
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mSceneFrameBuffer);
	glBlendEquation(GL_FUNC_ADD);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	mRenderWindow.UseProgram(mBlendProgram);
	const auto& locations(mRenderWindow.GetActiveProgramInfo().uniformLocations);
	glUniform4f(locations.at(mColorName), static_cast<float>(color.GetRed()),
		static_cast<float>(color.GetGreen()), static_cast<float>(color.GetBlue()),
		static_cast<float>(color.GetAlpha()));
	glUniform1i(locations.at(mCoverageName), 0);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, mTexture);
	glBindVertexArray(mEmptyVertexArray);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);

	glDisable(GL_SCISSOR_TEST);
	mRenderWindow.UseDefaultProgram();
	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			CurveDrawer
// Function:		FreeOpenGLObjects
//
// Description:		Releases OpenGL objects.  The shaders are owned by the
//					RenderWindow.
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
void CurveDrawer::FreeOpenGLObjects()
{
	if (!mInitialized)
		return;

	glDeleteFramebuffers(1, &mFrameBuffer);
	glDeleteTextures(1, &mTexture);
	glDeleteVertexArrays(1, &mEmptyVertexArray);
	mWidth = 0;
	mHeight = 0;
	mInitialized = false;
}

}// namespace LibPlot2D
