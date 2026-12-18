#pragma once

#include <opencv2/core.hpp>

struct Detection {

    cv::Rect2f box;
    float confidence = 0.0f;
    int class_id = 0;

};