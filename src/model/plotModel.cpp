/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotModel.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Description of a plot (curves and their names and styles), independent of how
//        it is displayed.

// Local headers
#include "lp2d/model/plotModel.h"

// Standard C++ headers
#include <algorithm>
#include <cassert>

namespace LibPlot2D
{

//=============================================================================
// Class:			PlotModel::Observer
// Function:		~Observer
//
// Description:		Destructor for Observer class.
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
PlotModel::Observer::~Observer()
{
	if (mModel)
		mModel->RemoveObserver(*this);
}

//=============================================================================
// Class:			PlotModel
// Function:		~PlotModel
//
// Description:		Destructor for PlotModel class.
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
PlotModel::~PlotModel()
{
	for (auto& observer : mObservers)
		observer->mModel = nullptr;
}

//=============================================================================
// Class:			PlotModel
// Function:		AddObserver
//
// Description:		Adds an object to notify when the model changes.
//
// Input Arguments:
//		observer	= Observer&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotModel::AddObserver(Observer& observer)
{
	assert(!observer.mModel && "observers can only observe one model");
	mObservers.push_back(&observer);
	observer.mModel = this;

	if (GetCurveCount() == 0 && mXLabel.IsEmpty())
		return;

	BeginUpdate();
	for (unsigned int i = 0; i < GetCurveCount(); ++i)
		observer.CurveAdded(i);
	if (!mXLabel.IsEmpty())
		observer.AxesChanged();
	EndUpdate();
}

//=============================================================================
// Class:			PlotModel
// Function:		RemoveObserver
//
// Description:		Stops notifying an object when the model changes.
//
// Input Arguments:
//		observer	= Observer&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotModel::RemoveObserver(Observer& observer)
{
	mObservers.erase(std::remove(mObservers.begin(), mObservers.end(), &observer), mObservers.end());
	observer.mModel = nullptr;
}

//=============================================================================
// Class:			PlotModel
// Function:		AddCurve
//
// Description:		Adds a curve with the default style.
//
// Input Arguments:
//		data	= std::unique_ptr<const Dataset2D>
//		name	= const wxString&
//		visible	= const bool&
//
// Output Arguments:
//		None
//
// Return Value:
//		unsigned int, index of the new curve
//
//=============================================================================
unsigned int PlotModel::AddCurve(std::unique_ptr<const Dataset2D> data,
	const wxString& name, const bool& visible)
{
	CurveStyle style;
	style.color = GetDefaultColor(GetCurveCount());
	style.visible = visible;
	return AddCurve(std::move(data), name, style);
}

//=============================================================================
// Class:			PlotModel
// Function:		AddCurve
//
// Description:		Adds a curve with the specified style.
//
// Input Arguments:
//		data	= std::unique_ptr<const Dataset2D>
//		name	= const wxString&
//		style	= const CurveStyle&
//
// Output Arguments:
//		None
//
// Return Value:
//		unsigned int, index of the new curve
//
//=============================================================================
unsigned int PlotModel::AddCurve(std::unique_ptr<const Dataset2D> data,
	const wxString& name, const CurveStyle& style)
{
	BeginUpdate();
	const unsigned int index(static_cast<unsigned int>(mDatasets.Add(std::move(data))));
	mCurves.push_back(Curve{ name, style });
	for (auto& observer : mObservers)
		observer->CurveAdded(index);
	EndUpdate();

	return index;
}

//=============================================================================
// Class:			PlotModel
// Function:		RemoveCurve
//
// Description:		Removes a curve and deletes its data.
//
// Input Arguments:
//		index	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotModel::RemoveCurve(const unsigned int& index)
{
	assert(index < GetCurveCount());

	BeginUpdate();
	for (auto& observer : mObservers)
		observer->CurveRemoved(index);
	mDatasets.Remove(index);
	mCurves.erase(mCurves.begin() + index);
	EndUpdate();
}

//=============================================================================
// Class:			PlotModel
// Function:		RemoveAllCurves
//
// Description:		Removes all of the curves.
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
void PlotModel::RemoveAllCurves()
{
	BeginUpdate();
	while (GetCurveCount() > 0)
		RemoveCurve(GetCurveCount() - 1);
	EndUpdate();
}

//=============================================================================
// Class:			PlotModel
// Function:		SetName
//
// Description:		Sets the name of a curve.
//
// Input Arguments:
//		index	= const unsigned int&
//		name	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotModel::SetName(const unsigned int& index, const wxString& name)
{
	BeginUpdate();
	mCurves[index].name = name;
	for (auto& observer : mObservers)
		observer->CurveChanged(index);
	EndUpdate();
}

//=============================================================================
// Class:			PlotModel
// Function:		SetStyle
//
// Description:		Sets the appearance of a curve.
//
// Input Arguments:
//		index	= const unsigned int&
//		style	= const CurveStyle&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotModel::SetStyle(const unsigned int& index, const CurveStyle& style)
{
	BeginUpdate();
	mCurves[index].style = style;
	for (auto& observer : mObservers)
		observer->CurveChanged(index);
	EndUpdate();
}

//=============================================================================
// Class:			PlotModel
// Function:		SetXLabel
//
// Description:		Sets the label for the x-axis.
//
// Input Arguments:
//		label	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotModel::SetXLabel(const wxString& label)
{
	// Observers are always notified, because the label of a plot can also be
	// changed directly
	BeginUpdate();
	mXLabel = label;
	for (auto& observer : mObservers)
		observer->AxesChanged();
	EndUpdate();
}

//=============================================================================
// Class:			PlotModel
// Function:		EndUpdate
//
// Description:		Ends a group of changes started with BeginUpdate().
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
void PlotModel::EndUpdate()
{
	assert(mUpdateDepth > 0);
	if (--mUpdateDepth > 0)
		return;

	for (auto& observer : mObservers)
		observer->UpdateFinished();
}

//=============================================================================
// Class:			PlotModel
// Function:		GetDefaultColor
//
// Description:		Returns the color assigned to new curves.
//
// Input Arguments:
//		index	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		Color
//
//=============================================================================
Color PlotModel::GetDefaultColor(const unsigned int& index)
{
	const unsigned int colorIndex(index % 12);
	if (colorIndex == 0)
		return Color::GetColor(0.84, 0.15, 0.16);// (red)
	else if (colorIndex == 1)
		return Color::GetColor(0.12, 0.42, 0.76);// (blue)
	else if (colorIndex == 2)
		return Color::GetColor(0.17, 0.63, 0.17);// (green)
	else if (colorIndex == 3)
		return Color::GetColor(0.90, 0.60, 0.00);// (gold)
	else if (colorIndex == 4)
		return Color::GetColor(0.00, 0.62, 0.65);// (teal)
	else if (colorIndex == 5)
		return Color::GetColor(0.80, 0.25, 0.72);// (magenta)
	else if (colorIndex == 6)
		return Color::GetColor(0.55, 0.34, 0.29);// (reddish brown)
	else if (colorIndex == 7)
		return Color::GetColor(0.48, 0.33, 0.78);// (purple)
	else if (colorIndex == 8)
		return Color::GetColor(0.10, 0.38, 0.20);// (dark green)
	else if (colorIndex == 9)
		return Color::GetColor(0.55, 0.54, 0.12);// (gold brown)
	else if (colorIndex == 10)
		return Color::GetColor(0.93, 0.50, 0.66);// (pink)
	else if (colorIndex == 11)
		return Color::ColorBlack;
	else
		assert(false);

	return Color::ColorBlack;
}

}// namespace LibPlot2D
