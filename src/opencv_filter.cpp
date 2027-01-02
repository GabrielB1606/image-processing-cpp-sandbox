#include "opencv_filter.hpp"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace {

bool has_rgba_buffer(const std::vector<std::uint8_t> &pixels, int width,
                     int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }

    const std::size_t widthSize = static_cast<std::size_t>(width);
    const std::size_t rows = static_cast<std::size_t>(height);
    if (widthSize > std::numeric_limits<std::size_t>::max() / 4) {
        return false;
    }

    const std::size_t rowBytes = widthSize * 4;
    return rowBytes <= std::numeric_limits<std::size_t>::max() / rows &&
           pixels.size() == rowBytes * rows;
}

void shift_spectrum(const cv::Mat &source, cv::Mat &destination,
                    bool inverse = false) {
    destination.create(source.size(), source.type());
    const std::size_t elementSize = source.elemSize();
    const int rowOffset = inverse ? (source.rows + 1) / 2 : source.rows / 2;
    const int columnOffset = inverse ? (source.cols + 1) / 2 : source.cols / 2;

    // Element-wise wrapping also handles odd dimensions from optimal DFT padding.
    for (int row = 0; row < source.rows; ++row) {
        const auto *sourceRow = source.ptr<std::uint8_t>(row);
        auto *destinationRow = destination.ptr<std::uint8_t>(
            (row + rowOffset) % source.rows);
        for (int column = 0; column < source.cols; ++column) {
            const int destinationColumn = (column + columnOffset) % source.cols;
            std::memcpy(destinationRow + destinationColumn * elementSize,
                        sourceRow + column * elementSize, elementSize);
        }
    }
}

cv::Mat make_padded_float(const cv::Mat &source) {
    cv::Mat floatingPoint;
    source.convertTo(floatingPoint, CV_32F);

    const int paddedRows = cv::getOptimalDFTSize(floatingPoint.rows);
    const int paddedColumns = cv::getOptimalDFTSize(floatingPoint.cols);
    cv::Mat padded;
    cv::copyMakeBorder(floatingPoint, padded, 0, paddedRows - floatingPoint.rows,
                       0, paddedColumns - floatingPoint.cols, cv::BORDER_CONSTANT,
                       cv::Scalar::all(0));
    return padded;
}

cv::Mat low_pass_channel(const cv::Mat &source) {
    cv::Mat padded = make_padded_float(source);
    cv::Mat spectrum;
    cv::dft(padded, spectrum, cv::DFT_COMPLEX_OUTPUT);

    cv::Mat centeredSpectrum;
    shift_spectrum(spectrum, centeredSpectrum);

    cv::Mat mask = cv::Mat::zeros(centeredSpectrum.size(), CV_32F);
    const int radius = std::max(1, std::min(mask.rows, mask.cols) / 8);
    cv::circle(mask, cv::Point(mask.cols / 2, mask.rows / 2), radius,
               cv::Scalar::all(1.0), cv::FILLED);

    std::vector<cv::Mat> planes;
    cv::split(centeredSpectrum, planes);
    planes[0] = planes[0].mul(mask);
    planes[1] = planes[1].mul(mask);
    cv::merge(planes, centeredSpectrum);

    shift_spectrum(centeredSpectrum, spectrum, true);
    cv::Mat filtered;
    cv::idft(spectrum, filtered, cv::DFT_SCALE | cv::DFT_REAL_OUTPUT);

    const cv::Rect imageBounds(0, 0, source.cols, source.rows);
    cv::Mat result;
    filtered(imageBounds).convertTo(result, CV_8U);
    return result;
}

void apply_grayscale(cv::Mat &rgba) {
    cv::Mat alpha;
    cv::extractChannel(rgba, alpha, 3);

    cv::Mat grayscale;
    cv::cvtColor(rgba, grayscale, cv::COLOR_RGBA2GRAY);
    cv::Mat result;
    cv::cvtColor(grayscale, result, cv::COLOR_GRAY2RGBA);
    cv::insertChannel(alpha, result, 3);
    result.copyTo(rgba);
}

void apply_gaussian_blur(cv::Mat &rgba) {
    cv::Mat alpha;
    cv::extractChannel(rgba, alpha, 3);

    cv::Mat result;
    cv::GaussianBlur(rgba, result, cv::Size(9, 9), 2.0);
    cv::insertChannel(alpha, result, 3);
    result.copyTo(rgba);
}

void apply_dft_spectrum(cv::Mat &rgba) {
    cv::Mat alpha;
    cv::extractChannel(rgba, alpha, 3);

    cv::Mat grayscale;
    cv::cvtColor(rgba, grayscale, cv::COLOR_RGBA2GRAY);
    cv::Mat padded = make_padded_float(grayscale);
    if (padded.rows > 1 && padded.cols > 1) {
        cv::Mat window;
        cv::createHanningWindow(window, padded.size(), CV_32F);
        cv::multiply(padded, window, padded);
    }

    cv::Mat spectrum;
    cv::dft(padded, spectrum, cv::DFT_COMPLEX_OUTPUT);
    std::vector<cv::Mat> planes;
    cv::split(spectrum, planes);

    cv::Mat magnitude;
    cv::magnitude(planes[0], planes[1], magnitude);
    magnitude += cv::Scalar::all(1.0);
    cv::log(magnitude, magnitude);

    cv::Mat centeredMagnitude;
    shift_spectrum(magnitude, centeredMagnitude);
    cv::Mat normalized;
    cv::normalize(centeredMagnitude, normalized, 0, 255, cv::NORM_MINMAX,
                  CV_8U);

    cv::Mat resized;
    cv::resize(normalized, resized, rgba.size(), 0.0, 0.0, cv::INTER_LINEAR);
    cv::Mat colorMap;
    cv::applyColorMap(resized, colorMap, cv::COLORMAP_TURBO);
    cv::Mat result;
    cv::cvtColor(colorMap, result, cv::COLOR_BGR2RGBA);
    cv::insertChannel(alpha, result, 3);
    result.copyTo(rgba);
}

void apply_dft_low_pass(cv::Mat &rgba) {
    std::vector<cv::Mat> channels;
    cv::split(rgba, channels);
    for (std::size_t i = 0; i < 3; ++i) {
        channels[i] = low_pass_channel(channels[i]);
    }
    cv::merge(channels, rgba);
}

} // namespace

bool OpenCvFilter::apply(std::vector<std::uint8_t> &pixels, int width,
                         int height, ImageFilterType filter) {
    if (!has_rgba_buffer(pixels, width, height)) {
        return false;
    }

    try {
        cv::Mat rgba(height, width, CV_8UC4, pixels.data());
        switch (filter) {
        case ImageFilterType::OpenCvGrayscale:
            apply_grayscale(rgba);
            return true;
        case ImageFilterType::OpenCvGaussianBlur:
            apply_gaussian_blur(rgba);
            return true;
        case ImageFilterType::OpenCvDftSpectrum:
            apply_dft_spectrum(rgba);
            return true;
        case ImageFilterType::OpenCvDftLowPass:
            apply_dft_low_pass(rgba);
            return true;
        default:
            return false;
        }
    } catch (const cv::Exception &) {
        return false;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool OpenCvFilter::is_opencv(ImageFilterType filter) {
    switch (filter) {
    case ImageFilterType::OpenCvGrayscale:
    case ImageFilterType::OpenCvGaussianBlur:
    case ImageFilterType::OpenCvDftSpectrum:
    case ImageFilterType::OpenCvDftLowPass:
        return true;
    default:
        return false;
    }
}

const char *OpenCvFilter::name(ImageFilterType filter) {
    switch (filter) {
    case ImageFilterType::OpenCvGrayscale:
        return "OpenCV Grayscale";
    case ImageFilterType::OpenCvGaussianBlur:
        return "OpenCV Gaussian Blur";
    case ImageFilterType::OpenCvDftSpectrum:
        return "OpenCV DFT Spectrum";
    case ImageFilterType::OpenCvDftLowPass:
        return "OpenCV DFT Low-Pass";
    default:
        return "Unknown filter";
    }
}
