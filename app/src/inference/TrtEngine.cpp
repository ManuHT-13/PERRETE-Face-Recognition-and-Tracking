#include "inference/TrtEngine.h"

#include <iostream>
#include <fstream>
#include <stdexcept>

namespace {

    // Throws if a CUDA call fails
    void checkCuda(cudaError_t err, const char* what) {
        if (err != cudaSuccess)
            throw std::runtime_error(std::string(what) + ": " + cudaGetErrorString(err));
    }

    // Number of elements of a tensor
    std::size_t elementCount(const nvinfer1::Dims& dims) {
        std::size_t count = 1;
        for (int i = 0; i < dims.nbDims; ++i) {
            if (dims.d[i] <= 0)
                throw std::runtime_error("Tensor has a dynamic or invalid dimension (rebuild the engine without 'dynamic')");
            count *= static_cast<std::size_t>(dims.d[i]);
        }
        return count;
    }

}

// Prints only warnings and errors
void TrtEngine::Logger::log(Severity severity, const char* msg) noexcept {
    if (severity <= Severity::kWARNING)
        std::cerr << "[TensorRT] " << msg << '\n';
}

TrtEngine::TrtEngine(const std::string &model_path) {

    // Reads the engine file
    std::ifstream model_file(model_path, std::ios::binary);

    if (!model_file.is_open())
        throw std::runtime_error("Couldn't open model in: " + model_path);

    model_file.seekg(0, std::ios::end);
    std::streamsize model_size = model_file.tellg();
    model_file.seekg(0, std::ios::beg);

    if (model_size <= 0)
        throw std::runtime_error("Model file is empty or has an invalid size: " + model_path);

    std::vector<char> file_buffer(static_cast<std::size_t>(model_size));
    model_file.read(file_buffer.data(), model_size);

    if (!model_file)
        throw std::runtime_error("Couldn't read the whole model file: " + model_path);

    // Creates the runtime to load the .engine model
    runtime_.reset(nvinfer1::createInferRuntime(logger_));

    if (!runtime_)
        throw std::runtime_error("Couldn't create the TensorRT runtime");

    // Deserializes the engine from the file bytes
    engine_.reset(runtime_->deserializeCudaEngine(file_buffer.data(), file_buffer.size()));

    if (!engine_)
        throw std::runtime_error("Couldn't deserialize the engine: " + model_path);

    // Creates the execution context
    context_.reset(engine_->createExecutionContext());

    if (!context_)
        throw std::runtime_error("Couldn't create the execution context");

    // Gets the input and output tensors
    if (engine_->getNbIOTensors() != 2)
        throw std::runtime_error("Expected a model with exactly 1 input and 1 output");

    for (int i = 0; i < engine_->getNbIOTensors(); ++i) {

        const char* name = engine_->getIOTensorName(i);

        if (engine_->getTensorDataType(name) != nvinfer1::DataType::kFLOAT)
            throw std::runtime_error(std::string("Tensor is not float32: ") + name);

        const nvinfer1::Dims dims = engine_->getTensorShape(name);

        if (engine_->getTensorIOMode(name) == nvinfer1::TensorIOMode::kINPUT) {
            // Input: [batch, channels, height, width]
            if (dims.nbDims != 4)
                throw std::runtime_error("Expected input shape [1, 3, H, W]");

            input_name_ = name;
            input_count_ = elementCount(dims);
            input_height_ = static_cast<int>(dims.d[2]);
            input_width_ = static_cast<int>(dims.d[3]);

        }
        else {
            // Output: [batch, attributes, candidates]
            if (dims.nbDims != 3)
                throw std::runtime_error("Expected output shape [1, attributes, candidates]");

            output_name_ = name;
            output_count_ = elementCount(dims);
            output_attributes_ = static_cast<int>(dims.d[1]);
            output_candidates_ = static_cast<int>(dims.d[2]);

        }

    }

    if (input_name_.empty() || output_name_.empty())
        throw std::runtime_error("Couldn't find both an input and an output tensor");

    // Reserves CUDA resources
    try {
        checkCuda(cudaMalloc(&d_in_, input_count_ * sizeof(float)), "cudaMalloc input");
        checkCuda(cudaMalloc(&d_out_, output_count_ * sizeof(float)), "cudaMalloc output");

        // Tells the context where each tensor lives in gpu memory
        if (!context_->setTensorAddress(input_name_.c_str(), d_in_) ||
            !context_->setTensorAddress(output_name_.c_str(), d_out_))
            throw std::runtime_error("Couldn't set the tensor addresses");

        checkCuda(cudaStreamCreate(&stream_), "cudaStreamCreate");
    }
    catch (...) {
        releaseCudaResources();
        throw;
    }

}

// Only the CUDA resources need manual cleanup because the trt members are unique pointers
TrtEngine::~TrtEngine() {
    if (stream_)
        cudaStreamSynchronize(stream_);

    releaseCudaResources();
}

void TrtEngine::infer(const std::vector<float>& input, std::vector<float>& output) {

    // Check input size
    if (input.size() != input_count_)
        throw std::runtime_error("Wrong input size in inference: expected " + std::to_string(input_count_) +
                                 " floats, got " + std::to_string(input.size()));

    // Output gets the model output size
    output.resize(output_count_);

    // Cpu to gpu mem allocation
    checkCuda(cudaMemcpyAsync(d_in_, input.data(), input_count_ * sizeof(float), cudaMemcpyHostToDevice, stream_), "cudaMemcpyAsync input");

    // Runs the model in background
    if (!context_->enqueueV3(stream_))
        throw std::runtime_error("TensorRT enqueueV3 failed");

    // Gpu to cpu
    checkCuda(cudaMemcpyAsync(output.data(), d_out_, output_count_ * sizeof(float), cudaMemcpyDeviceToHost, stream_),"cudaMemcpyAsync output");

    // Wait till the operation is done
    checkCuda(cudaStreamSynchronize(stream_), "cudaStreamSynchronize");
    
}

void TrtEngine::releaseCudaResources() noexcept {
    if (stream_) {
        cudaStreamDestroy(stream_);
        stream_ = nullptr;
    }
    if (d_in_) {
        cudaFree(d_in_);
        d_in_ = nullptr;
    }
    if (d_out_) {
        cudaFree(d_out_);
        d_out_ = nullptr;
    }
}