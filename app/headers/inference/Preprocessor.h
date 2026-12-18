#pragma once

#include <opencv2/core.hpp>

#include "TrtEngine.h"


struct LetterboxInfo {

    float scale;
    int pad_x;
    int pad_y;

};

class Preprocessor {

public:

    Preprocessor(int width, int height): w_(width), h_(height) {}

    // Prepares the image to be inferred by the engine
    LetterboxInfo preprocess(const cv::Mat& frame, std::vector<float>& output) const;

private:

    // Desired size values of engine
    int w_;
    int h_;

    // Rescales the image to the size required by the engine with letterbox
    cv::Mat rescale(const cv::Mat& frame, LetterboxInfo& letterbox_info) const;

    // Converts from Blue Green Red to Red Green Blue
    cv::Mat bgrToRgb(const cv::Mat& rescaled_frame) const;

    // Converts matrix value from uint8 to float
    cv::Mat uint8ToFloat(const cv::Mat& rgb_frame) const;

    // Converts the HWC matrix to a CHW float vector
    void hwcToChw(const cv::Mat& float_frame, std::vector<float>& output) const;

};