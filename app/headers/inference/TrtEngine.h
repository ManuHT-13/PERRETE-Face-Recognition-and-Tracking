#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <NvInfer.h>

#include <cuda_runtime_api.h>


class TrtEngine {

public:

	explicit TrtEngine(const std::string& model_path);
	~TrtEngine();

	// Not copyable because of the gpu usage
	TrtEngine(const TrtEngine&) = delete;
	TrtEngine& operator=(const TrtEngine&) = delete;

	// Runs the model on the gpu.
	void infer(const std::vector<float>& input, std::vector<float>& output);

	// Input image size expected by the model
	int getInputWidth() const { return input_width_; }
	int getInputHeight() const { return input_height_; }

	// Output layout
	int getOutputAttributes() const { return output_attributes_; }
	int getOutputCandidates() const { return output_candidates_; }

	// Total number of floats in each tensor
	std::size_t getInputElementCount() const { return input_count_; }
	std::size_t getOutputElementCount() const { return output_count_; }

private:

	// Obligatory class for TensorRT, log receives the lib messages
	class Logger : public nvinfer1::ILogger {
	public:
		void log(Severity severity, const char* msg) noexcept override;
	};

	Logger logger_;

	// Loads the .engine model
	std::unique_ptr<nvinfer1::IRuntime> runtime_;

	// Loaded frozen model ready for inference
	std::unique_ptr<nvinfer1::ICudaEngine> engine_;

	// State of a concrete execution
	std::unique_ptr<nvinfer1::IExecutionContext> context_;

	// Stream of cuda operations on the gpu
	cudaStream_t stream_ = nullptr;

	// Tensor names needed by setTensorAddress
	std::string input_name_;
	std::string output_name_;

	// Tensor shapes read from the .engine 
	int input_width_ = 0;
	int input_height_ = 0;
	int output_attributes_ = 0;
	int output_candidates_ = 0;

	// Number of floats in each buffer
	std::size_t input_count_ = 0;
	std::size_t output_count_ = 0;

	// Gpu buffers
	void* d_in_ = nullptr;
	void* d_out_ = nullptr;

	// Frees the stream and the gpu buffers (the non-RAII resources).
	// Used by the destructor and when the constructor fails halfway.
	void releaseCudaResources() noexcept;

};
