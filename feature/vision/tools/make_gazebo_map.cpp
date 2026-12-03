/**
 * 生成 Gazebo 使用的复杂地面正射纹理，与内部合成场景共用图案生成算法。
 * 输入：第一个参数为输出 PNG 路径，可选第二个参数为整数种子（默认 7）。
 * 步骤：严格解析种子 → 生成 1600×1200 图案 → 创建输出目录 → 保存 PNG。
 * 结果：按 3.2×2.4 米铺设时为 2 毫米/像素；该图片也可作为定位器地图。
 * 这只是正式图案公布前的代理背景，不包含蓝布和黄胶带；边界在世界文件中独立绘制。
 */
#include "SyntheticScene.h"

#include <charconv>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) {
    try {
        if (argc < 2 || argc > 3) {
            std::cerr << "用法: vision_make_map 输出.png [整数种子]\n";
            return 2;
        }
        int seed = 7;
        if (argc == 3) {
            const std::string text(argv[2]);
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), seed);
            if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
                throw std::invalid_argument("种子必须为 int 范围内的整数");
        }
        const std::filesystem::path output(argv[1]);
        if (output.has_parent_path()) std::filesystem::create_directories(output.parent_path());
        if (!vision::writeSyntheticMap(output.string(), seed, {1600, 1200}))
            throw std::runtime_error("无法生成或保存地图");
        std::cout << output << " : 1600×1200 px，场地 3.2×2.4 m，seed=" << seed << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
