#include <iostream>
#include <filesystem>
#include <string>
#include <vector>
#include <unordered_map>
#include <chrono>
#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

static const std::unordered_map<std::string, std::string> EXT_TO_CATEGORY = {
    {".jpg","Images"},{".jpeg","Images"},{".png","Images"},{".gif","Images"},
    {".webp","Images"},{".bmp","Images"},{".svg","Images"},
    {".pdf","Documents"},{".doc","Documents"},{".docx","Documents"},{".txt","Documents"},
    {".xls","Documents"},{".xlsx","Documents"},{".ppt","Documents"},{".pptx","Documents"},
    {".csv","Documents"},{".md","Documents"},
    {".zip","Archives"},{".rar","Archives"},{".7z","Archives"},
    {".tar","Archives"},{".gz","Archives"},
    {".exe","Installers"},{".msi","Installers"},{".dmg","Installers"},
    {".pkg","Installers"},{".deb","Installers"},{".rpm","Installers"},{".apk","Installers"},
    {".mp4","Video"},{".mkv","Video"},{".avi","Video"},{".mov","Video"},{".webm","Video"},
    {".mp3","Audio"},{".wav","Audio"},{".flac","Audio"},{".ogg","Audio"},{".m4a","Audio"},
};

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::string category_for(const fs::path& p) {
    std::string ext = to_lower(p.extension().string());
    auto it = EXT_TO_CATEGORY.find(ext);
    return (it != EXT_TO_CATEGORY.end()) ? it->second : "Other";
}

fs::path unique_destination(const fs::path& dir, const fs::path& filename) {
    fs::path candidate = dir / filename;
    if (!fs::exists(candidate)) return candidate;

    std::string stem = filename.stem().string();
    std::string ext = filename.extension().string();
    for (int i = 1; i < 100000; ++i) {
        fs::path next = dir / (stem + "_" + std::to_string(i) + ext);
        if (!fs::exists(next)) return next;
    }
    throw std::runtime_error("Could not find unique name for " + filename.string());
}

int main(int argc, char** argv) {
    fs::path target = fs::current_path() / "Downloads";
    if (argc >= 2) target = argv[1];

    bool dry_run = false;
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--dry-run") dry_run = true;
    }

    std::cout << "Folder: " << target.string()
        << (dry_run ? "  [DRY-RUN]" : "") << "\n";

    if (!fs::exists(target) || !fs::is_directory(target)) {
        std::cerr << "Error: folder does not exist or is not a directory.\n";
        return 1;
    }

    auto t0 = std::chrono::steady_clock::now();

    int moved = 0, skipped = 0, errors = 0;
    std::vector<fs::path> files;

    for (const auto& entry : fs::directory_iterator(target)) {
        const auto& p = entry.path();
        std::string name = p.filename().string();

        if (entry.is_directory()) continue;
        if (!name.empty() && name[0] == '.') continue;
        if (entry.is_symlink()) { ++skipped; continue; }

        files.push_back(p);
    }

    std::sort(files.begin(), files.end());

    for (const auto& file : files) {
        try {
            std::string cat = category_for(file);
            fs::path dest_dir = target / cat;
            if (!dry_run) fs::create_directories(dest_dir);

            fs::path dest = unique_destination(dest_dir, file.filename());

            std::cout << (dry_run ? "[DRY] " : "") << file.filename().string()
                << "  ->  " << cat << "/" << dest.filename().string() << "\n";

            if (!dry_run) {
                std::error_code ec;
                fs::rename(file, dest, ec);
                if (ec) {
                    fs::copy_file(file, dest, fs::copy_options::overwrite_existing, ec);
                    if (ec) {
                        std::cerr << "  ! Move error: " << ec.message() << "\n";
                        ++errors;
                        continue;
                    }
                    fs::remove(file, ec);
                    if (ec) {
                        std::cerr << "  ! Copied but could not remove original: " << ec.message() << "\n";
                        ++errors;
                        continue;
                    }
                }
            }
            ++moved;
        }
        catch (const std::exception& e) {
            std::cerr << "  ! " << file.filename().string() << ": " << e.what() << "\n";
            ++errors;
        }
    }

    auto t1 = std::chrono::steady_clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();

    std::cout << "\nResult: moved " << moved
        << ", skipped " << skipped
        << ", errors " << errors
        << " in " << secs << " s.\n";

    return errors ? 2 : 0;
}