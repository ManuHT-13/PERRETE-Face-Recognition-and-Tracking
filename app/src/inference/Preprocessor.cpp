#include "inference/Preprocessor.h"

#include <cmath>
#include <algorithm>

cv::Mat Preprocessor::rescale(const cv::Mat& frame, LetterboxInfo& letterbox_info) const {

    letterbox_info.scale = std::min((float) w_ / frame.cols, (float) h_ / frame.rows);
    int new_w = std::round(letterbox_info.scale * frame.cols);

}

cv::Mat Preprocessor::bgrToRgb(const cv::Mat& rescaled_frame) const {


    
}

cv::Mat Preprocessor::uint8ToFloat(const cv::Mat& rgb_frame) const {



}

void Preprocessor::hwcToChw(const cv::Mat& float_frame, std::vector<float>& output) const {



}

LetterboxInfo Preprocessor::preprocess(const cv::Mat& frame, std::vector<float>& output) const {

    LetterboxInfo letterbox_info;

    cv::Mat rescaled_frame = rescale(frame, letterbox_info);
    cv::Mat rgb_frame = bgrToRgb(rescaled_frame);
    cv::Mat float_frame = uint8ToFloat(rgb_frame);
    
    hwcToChw(float_frame, output);

    return letterbox_info;

}