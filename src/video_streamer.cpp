#include <rclcpp/rclcpp.hpp>
#include <yaml-cpp/yaml.h>
#include <chrono>
#include <ctime>
#include <string>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <csignal>
#include <unistd.h>
#include <sys/wait.h>

pid_t gst_pid = -1;  // 保存GStreamer子进程PID

void signal_handler([[maybe_unused]] int signum) {
    if (gst_pid > 0) {
        std::cout << "🛑 捕获 SIGINT，终止 GStreamer 流程 (pid=" << gst_pid << ") ..." << std::endl;
        kill(gst_pid, SIGINT);
        waitpid(gst_pid, nullptr, 0);
    }
    rclcpp::shutdown();
}

class CameraStreamer : public rclcpp::Node {
public:
    CameraStreamer() : Node("camera_streamer") {
        this->declare_parameter<std::string>("gstreamer_pipeline", "");
        std::string pipeline_template;
        this->get_parameter("gstreamer_pipeline", pipeline_template);

        if (pipeline_template.empty()) {
            RCLCPP_ERROR(this->get_logger(), "❌ 未提供 gstreamer_pipeline 参数");
            rclcpp::shutdown();
            return;
        }

        const std::string config_path = "/home/khadas/roaf3d_ws_loop/src/camera/config/config.yaml";
        YAML::Node config;
        try {
            config = YAML::LoadFile(config_path);
        } catch (const YAML::BadFile& e) {
            RCLCPP_ERROR(this->get_logger(), "❌ 配置文件加载失败: %s", e.what());
            rclcpp::shutdown();
            return;
        }

        if (!config["priorfilename"]) {
            RCLCPP_ERROR(this->get_logger(), "❌ 配置文件中缺少 priorfilename 字段");
            rclcpp::shutdown();
            return;
        }

        std::string prior_filename = config["priorfilename"].as<std::string>();
        std::string folder_path = "/home/khadas/phy_camera/camera_" + prior_filename;

        try {
            if (std::filesystem::exists(folder_path)) {
                for (const auto& entry : std::filesystem::directory_iterator(folder_path)) {
                    std::filesystem::remove_all(entry);
                }
                RCLCPP_INFO(this->get_logger(), "✅ 清空已有目录: %s", folder_path.c_str());
            } else {
                std::filesystem::create_directories(folder_path);
                RCLCPP_INFO(this->get_logger(), "✅ 创建目录: %s", folder_path.c_str());
            }
        } catch (const std::filesystem::filesystem_error& e) {
            RCLCPP_ERROR(this->get_logger(), "❌ 处理目录失败: %s", e.what());
            rclcpp::shutdown();
            return;
        }

        auto now = std::chrono::system_clock::now();
        auto t_c = std::chrono::system_clock::to_time_t(now);
        std::tm tm = *std::localtime(&t_c);

        std::ostringstream output_path_stream;
        output_path_stream << folder_path << "/video_"
                           << std::put_time(&tm, "%Y%m%d_%H%M%S") << ".mp4";
        std::string output_path = output_path_stream.str();

        std::string final_pipeline = pipeline_template;
        size_t pos = final_pipeline.find("{output}");
        if (pos != std::string::npos) {
            final_pipeline.replace(pos, 8, output_path);
        } else {
            RCLCPP_WARN(this->get_logger(), "⚠️ 未找到 {output} 占位符，使用原始 pipeline");
        }

        RCLCPP_INFO(this->get_logger(), "🚀 启动 GStreamer:\n%s", final_pipeline.c_str());

        // 使用 fork + execl 启动 GStreamer
        gst_pid = fork();
        if (gst_pid == 0) {
            // 子进程：执行 GStreamer
            std::string cmd = "gst-launch-1.0 -e " + final_pipeline;
            RCLCPP_INFO(this->get_logger(), "📋 执行命令：%s", cmd.c_str());

            execl("/bin/bash", "bash", "-c", cmd.c_str(), (char*)NULL);
            perror("❌ GStreamer 启动失败");
            exit(1);
        } else if (gst_pid > 0) {
            RCLCPP_INFO(this->get_logger(), "🎥 GStreamer 正在录制到: %s (pid=%d)", output_path.c_str(), gst_pid);
        } else {
            RCLCPP_ERROR(this->get_logger(), "❌ fork() 失败");
            rclcpp::shutdown();
        }
    }

    ~CameraStreamer() {
        if (gst_pid > 0) {
            kill(gst_pid, SIGINT);
            waitpid(gst_pid, nullptr, 0);
            RCLCPP_INFO(this->get_logger(), "✅ GStreamer 进程已终止");
        }
    }
};

int main(int argc, char **argv) {
    rclcpp::init(argc, argv);
    signal(SIGINT, signal_handler);  // 注册中断信号
    auto node = std::make_shared<CameraStreamer>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
