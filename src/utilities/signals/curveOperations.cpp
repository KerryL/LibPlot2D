/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  curveOperations.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Creates new datasets from existing ones.

// Local headers
#include "lp2d/utilities/signals/curveOperations.h"
#include "lp2d/utilities/math/plotMath.h"
#include "lp2d/utilities/signals/derivative.h"
#include "lp2d/utilities/signals/filter.h"
#include "lp2d/utilities/signals/integral.h"
#include "lp2d/utilities/signals/rms.h"

// Standard C++ headers
#include <cmath>

namespace LibPlot2D
{

//=============================================================================
// Class:			CurveOperations
// Function:		Derivative
//
// Description:		Computes the derivative of the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::Derivative(const Dataset2D& data)
{
	return std::make_unique<Dataset2D>(DiscreteDerivative::ComputeTimeHistory(data));
}

//=============================================================================
// Class:			CurveOperations
// Function:		Integral
//
// Description:		Computes the integral of the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::Integral(const Dataset2D& data)
{
	return std::make_unique<Dataset2D>(DiscreteIntegral::ComputeTimeHistory(data));
}

//=============================================================================
// Class:			CurveOperations
// Function:		RMS
//
// Description:		Computes the RMS of the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::RMS(const Dataset2D& data)
{
	return std::make_unique<Dataset2D>(RootMeanSquare::ComputeTimeHistory(data));
}

//=============================================================================
// Class:			CurveOperations
// Function:		BitMask
//
// Description:		Gets the value of one bit of the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//		bit		= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::BitMask(const Dataset2D& data, const unsigned int& bit)
{
	return std::make_unique<Dataset2D>(PlotMath::ApplyBitMask(data, bit));
}

//=============================================================================
// Class:			CurveOperations
// Function:		TimeShift
//
// Description:		Adds a constant to the X data.
//
// Input Arguments:
//		data	= const Dataset2D&
//		shift	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::TimeShift(const Dataset2D& data, const double& shift)
{
	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(data));
	result->XShift(shift);
	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		ScaleX
//
// Description:		Multiplies the X data by a constant.
//
// Input Arguments:
//		data	= const Dataset2D&
//		factor	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::ScaleX(const Dataset2D& data, const double& factor)
{
	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(data));
	result->MultiplyXData(factor);
	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		Unwrap
//
// Description:		Removes jumps from data that rolls over.
//
// Input Arguments:
//		data	= const Dataset2D&
//		rolloverPoint	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::Unwrap(const Dataset2D& data, const double& rolloverPoint)
{
	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(data));
	result->UnwrapData(rolloverPoint);
	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		Wrap
//
// Description:		Makes the data roll over at the specified value.
//
// Input Arguments:
//		data	= const Dataset2D&
//		rolloverPoint	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::Wrap(const Dataset2D& data, const double& rolloverPoint)
{
	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(data));
	result->WrapData(rolloverPoint);
	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		CropX
//
// Description:		Gets the portion of the data within a range of X values.
//
// Input Arguments:
//		data	= const Dataset2D&
//		min		= const double&
//		max		= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::CropX(const Dataset2D& data,
	const double& min, const double& max)
{
	std::vector<double>::size_type start(0);
	while (start < data.GetNumberOfPoints() && data.GetX()[start] < min)
		++start;

	std::vector<double>::size_type end(start);
	while (end < data.GetNumberOfPoints() && data.GetX()[end] < max)
		++end;

	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(end - start));
	for (auto i = start; i < end; ++i)
	{
		result->GetX()[i - start] = data.GetX()[i];
		result->GetY()[i - start] = data.GetY()[i];
	}

	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		ApplyFilter
//
// Description:		Applies a filter to the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//		numerator	= const std::string&
//		denominator	= const std::string&
//		phaseless	= const bool&
//		xFactor		= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::ApplyFilter(const Dataset2D& data,
	const std::string& numerator, const std::string& denominator,
	const bool& phaseless, const double& xFactor)
{
	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(data));
	if (result->GetNumberOfPoints() == 0)
		return result;

	Filter filter(xFactor / data.GetAverageDeltaX(),
		Filter::CoefficientsFromString(numerator),
		Filter::CoefficientsFromString(denominator), data.GetY()[0]);

	for (auto& y : result->GetY())
		y = filter.Apply(y);

	// For phaseless filter, re-apply the same filter backwards
	if (phaseless)
	{
		result->Reverse();
		filter.Initialize(result->GetY()[0]);
		for (auto& y : result->GetY())
			y = filter.Apply(y);
		result->Reverse();
	}

	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		Fit
//
// Description:		Fits a polynomial to the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//		order	= const unsigned int&
//		fit		= CurveFit::PolynomialFit&, set to describe the fit
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::Fit(const Dataset2D& data,
	const unsigned int& order, CurveFit::PolynomialFit& fit)
{
	fit = CurveFit::DoPolynomialFit(data, order);

	std::unique_ptr<Dataset2D> result(std::make_unique<Dataset2D>(data));
	for (std::vector<double>::size_type i = 0; i < result->GetNumberOfPoints(); ++i)
		result->GetY()[i] = CurveFit::EvaluateFit(result->GetX()[i], fit);

	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		FFT
//
// Description:		Computes an FFT of the data.
//
// Input Arguments:
//		data	= const Dataset2D&
//		options	= const FFTOptions&
//		xFactor	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> CurveOperations::FFT(const Dataset2D& data,
	const FFTOptions& options, const double& xFactor)
{
	std::unique_ptr<Dataset2D> result(FastFourierTransform::ComputeFFT(data,
		options.window, options.windowSize, options.overlap, options.subtractMean));
	result->MultiplyXData(xFactor);
	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		FRF
//
// Description:		Computes a frequency response.
//
// Input Arguments:
//		input	= const Dataset2D&
//		output	= const Dataset2D&
//		options	= const FRFOptions&
//		xFactor	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		FrequencyResponse
//
//=============================================================================
CurveOperations::FrequencyResponse CurveOperations::FRF(const Dataset2D& input,
	const Dataset2D& output, const FRFOptions& options, const double& xFactor)
{
	FrequencyResponse result;
	result.amplitude = std::make_unique<Dataset2D>();
	if (options.computePhase)
		result.phase = std::make_unique<Dataset2D>();
	if (options.computeCoherence)
		result.coherence = std::make_unique<Dataset2D>();

	FastFourierTransform::ComputeFRF(input, output, options.averages,
		FastFourierTransform::WindowType::Hann, options.moduloPhase,
		*result.amplitude, result.phase.get(), result.coherence.get());

	result.amplitude->MultiplyXData(xFactor);
	if (result.phase)
		result.phase->MultiplyXData(xFactor);
	if (result.coherence)
		result.coherence->MultiplyXData(xFactor);

	return result;
}

//=============================================================================
// Class:			CurveOperations
// Function:		GetFitName
//
// Description:		Creates a name that includes the equation for a fit.
//
// Input Arguments:
//		fit			= const CurveFit::PolynomialFit&
//		curveNumber	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxString
//
//=============================================================================
wxString CurveOperations::GetFitName(const CurveFit::PolynomialFit& fit,
	const unsigned int& curveNumber)
{
	wxString name, termString;
	name.Printf("Fit [%u] (R^2 = %0.2f): ", curveNumber, fit.rSquared);

	unsigned int i;
	for (i = 0; i <= fit.order; ++i)
	{
		if (i == 0)
			termString.Printf("%1.2e", fit.coefficients[i]);
		else if (i == 1)
			termString.Printf("%0.2ex", fabs(fit.coefficients[i]));
		else
			termString.Printf("%0.2ex^%i", fabs(fit.coefficients[i]), i);

		if (i < fit.order)
		{
			if (fit.coefficients[i + 1] > 0.0)
				termString.Append(_T(" + "));
			else
				termString.Append(_T(" - "));
		}
		name.Append(termString);
	}

	return name;
}

}// namespace LibPlot2D
