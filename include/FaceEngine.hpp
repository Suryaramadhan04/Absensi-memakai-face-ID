#pragma once

#include <string>
#include <vector>

#ifdef HAS_OPENCV
#include <opencv2/objdetect/face.hpp>
#include <opencv2/core.hpp>
#endif

namespace absensi
{

    using Embedding = std::vector<float>;

    struct FaceAnalysisResult
    {
        bool face_detected = false;
        bool liveness_passed = false;
        double liveness_score = 0.0;
        int face_count = 0;
        std::string engine_mode;
        std::string message;
        Embedding embedding;
    };

    struct MatchResult
    {
        bool matched = false;
        std::string user_id;
        std::string user_name;
        double similarity = 0.0;
    };

    class FaceEngine
    {
    public:
        explicit FaceEngine(const std::string &models_dir);
        ~FaceEngine();

        FaceAnalysisResult analyzeFrame(const std::string &image_payload, const std::string &liveness_challenge = "");

        static double cosineSimilarity(const Embedding &a, const Embedding &b);
        static void normalizeL2(Embedding &emb);
        static std::string serializeEmbedding(const Embedding &emb);
        static Embedding deserializeEmbedding(const std::string &data);

        std::string modeName() const { return mode_; }

    private:
        std::string models_dir_;
        std::string mode_ = "C++ Feature/DNN Hybrid Engine";
        bool dnn_ready_ = false;

#ifdef HAS_OPENCV
        cv::Ptr<cv::FaceDetectorYN> detector_;
        cv::Ptr<cv::FaceRecognizerSF> recognizer_;
        cv::Mat decodeBase64Image(const std::string &payload) const;
#endif

        void initModels();
        Embedding extractSimulatedEmbedding(const std::string &payload) const;
        double evaluateLiveness(const std::string &payload, const std::string &challenge) const;
    };

} // namespace absensi
