/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  modelTests.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Tests for the plot model.  These do not require a window.

// Local headers
#include "plotFixture.h"
#include "testFramework.h"

// LibPlot2D headers
#include "lp2d/model/plotModel.h"

using namespace LibPlot2D;

/// Records the notifications it receives.
class RecordingObserver : public PlotModel::Observer
{
public:
	wxString log;
	double removedValue = 0.0;

	bool HasModel() const { return GetModel() != nullptr; }

private:
	void CurveAdded(const unsigned int& index) override { log += wxString::Format("add%u ", index); }
	void CurveRemoved(const unsigned int& index) override
	{
		log += wxString::Format("remove%u ", index);
		removedValue = GetModel()->GetData(index).GetY()[0];// Data must still exist
	}
	void CurveChanged(const unsigned int& index) override { log += wxString::Format("change%u ", index); }
	void AxesChanged() override { log += "axes "; }
	void UpdateFinished() override { log += "finished "; }
};

static std::unique_ptr<Dataset2D> MakeConstant(const double& value)
{
	return MakeDataset({ 0.0, 1.0 }, { value, value });
}

TEST(ModelNotifiesObservers)
{
	PlotModel model;
	RecordingObserver observer;
	model.AddObserver(observer);
	CHECK_TEXT(observer.log, wxEmptyString);

	model.AddCurve(MakeConstant(5.0), _T("a"));
	model.AddCurve(MakeConstant(6.0), _T("b"), false);
	CHECK_TEXT(observer.log, _T("add0 finished add1 finished "));
	CHECK(model.GetStyle(0).visible && !model.GetStyle(1).visible);

	observer.log.Clear();
	model.RemoveCurve(0);
	CHECK_TEXT(observer.log, _T("remove0 finished "));
	CHECK_NEAR(observer.removedValue, 5.0, 0.0);
	CHECK(model.GetCurveCount() == 1);
	CHECK_TEXT(model.GetName(0), _T("b"));

	observer.log.Clear();
	model.SetName(0, _T("c"));
	model.SetXLabel(_T("X"));
	CHECK_TEXT(observer.log, _T("change0 finished axes finished "));
}

TEST(ModelCombinesUpdates)
{
	PlotModel model;
	RecordingObserver observer;
	model.AddObserver(observer);
	model.BeginUpdate();
	model.AddCurve(MakeConstant(5.0), _T("a"));
	model.BeginUpdate();
	model.SetStyle(0, CurveStyle());
	model.EndUpdate();
	model.RemoveAllCurves();
	CHECK_TEXT(observer.log, _T("add0 change0 remove0 "));
	model.EndUpdate();
	CHECK_TEXT(observer.log, _T("add0 change0 remove0 finished "));
}

TEST(ModelReportsExistingCurvesToNewObservers)
{
	PlotModel model;
	model.AddCurve(MakeConstant(5.0), _T("a"));
	model.AddCurve(MakeConstant(6.0), _T("b"));
	model.SetXLabel(_T("X"));

	RecordingObserver observer;
	model.AddObserver(observer);
	CHECK_TEXT(observer.log, _T("add0 add1 axes finished "));
}

TEST(ModelAndObserverCanBeDestroyedInAnyOrder)
{
	RecordingObserver survivor;
	{
		PlotModel model;
		model.AddObserver(survivor);
		CHECK(survivor.HasModel());
		{
			RecordingObserver temporary;
			model.AddObserver(temporary);
		}
		model.AddCurve(MakeConstant(5.0), _T("a"));
		CHECK_TEXT(survivor.log, _T("add0 finished "));
	}
	CHECK(!survivor.HasModel());
}

TEST(ModelAssignsDifferentColors)
{
	const wxColour first(PlotModel::GetDefaultColor(0).ToWxColor());
	for (unsigned int i = 1; i < 12; ++i)
		CHECK(PlotModel::GetDefaultColor(i).ToWxColor() != first);
	CHECK(PlotModel::GetDefaultColor(12).ToWxColor() == first);
}
