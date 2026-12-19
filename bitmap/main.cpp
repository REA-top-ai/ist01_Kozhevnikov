#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

// функция со слайда: читает первые size байт файла
static bool load_file_bytes(const char* path, unsigned char* headers, const int size) {

    std::ifstream file(path, std::ios::binary);

    if (!file) { return false; }

    file.read(reinterpret_cast<char*>(headers), size);
    return true;
}

// все байты файла лежат здесь
std::vector<unsigned char> data;

// собирает число из size байт, начиная с позиции pos
// (в BMP младший байт идёт первым)
std::uint32_t read_number(int pos, int size) {
    std::uint32_t result = 0;
    for (int i = 0; i < size; i++) {
        result = result + (static_cast<std::uint32_t>(data[pos + i]) << (8 * i));
    }
    return result;
}

// печатает одно поле заголовка в формате из примера
void print_field(const char* name, int pos, int size) {
    std::cout << size << "b headers." << name << " : " << read_number(pos, size) << std::endl;
}

// печатает цвет пикселя в столбце x и строке y (строки считаем сверху)
void print_color(const char* name, int x, int y) {
    int width = static_cast<int>(read_number(18, 4));
    int height = static_cast<int>(read_number(22, 4)); // может быть отрицательной
    int bits = static_cast<int>(read_number(28, 2));
    int data_offset = static_cast<int>(read_number(10, 4));

    // если высота положительная, строки в файле лежат снизу вверх,
    // если отрицательная - сверху вниз
    int row = y;
    if (height > 0) {
        row = height - 1 - y;
    }

    // длина строки в байтах всегда кратна 4
    int row_size = (width * bits + 31) / 32 * 4;
    int row_start = data_offset + row * row_size;

    int blue, green, red;

    if (bits == 24 || bits == 32) {
        // цвет лежит прямо в пикселе в порядке B, G, R
        int pixel = row_start + x * (bits / 8);
        blue = data[pixel];
        green = data[pixel + 1];
        red = data[pixel + 2];
    } else {
        // 1, 4 или 8 бит: в пикселе лежит номер цвета в палитре
        int bit_position = x * bits;                 // какой по счёту бит
        int byte = data[row_start + bit_position / 8];
        int shift = 8 - bits - bit_position % 8;     // первый пиксель - старшие биты
        int index = (byte >> shift) & ((1 << bits) - 1);

        // палитра идёт сразу после заголовков, каждый цвет - 4 байта (B, G, R, 0)
        int palette = 14 + static_cast<int>(read_number(14, 4));
        int color = palette + index * 4;
        blue = data[color];
        green = data[color + 1];
        red = data[color + 2];
    }

    std::cout << name << " R: " << red << " G: " << green << " B: " << blue << std::endl;
}

int main(const int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "image.bmp";

    // читаем весь файл целиком
    if (!std::filesystem::exists(path)) {
        std::cout << "Cannot open file: " << path << std::endl;
        return 1;
    }
    data.resize(std::filesystem::file_size(path));
    if (!load_file_bytes(path, data.data(), static_cast<int>(data.size()))) {
        std::cout << "Cannot open file: " << path << std::endl;
        return 1;
    }

    // проверяем, что это BMP (файл начинается с букв BM)
    if (data.size() < 54 || data[0] != 'B' || data[1] != 'M') {
        std::cout << "This is not a BMP file" << std::endl;
        return 1;
    }

    // заголовок
    std::cout << "2b headers.bitmap_signature : " << data[0] << data[1] << std::endl;
    print_field("bitmap_file_size", 2, 4);
    print_field("bitmap_data_offset", 10, 4);
    print_field("bitmap_info_header_size", 14, 4);
    print_field("bitmap_width", 18, 4);
    std::cout << "4b headers.bitmap_height : " << static_cast<int>(read_number(22, 4)) << std::endl;
    print_field("bitmap_planes", 26, 2);
    print_field("bitmap_bits_per_pixel", 28, 2);
    print_field("bitmap_compression", 30, 4);
    print_field("bitmap_image_size", 34, 4);
    print_field("bitmap_XpixelsPerM", 38, 4);
    print_field("bitmap_YpixelsPerM", 42, 4);
    print_field("bitmap_ColorsUsed", 46, 4);
    print_field("bitmap_ColorsImportant", 50, 4);

    // цвета в углах
    int width = static_cast<int>(read_number(18, 4));
    int height = static_cast<int>(read_number(22, 4));
    if (height < 0) {
        height = -height; // отрицательная высота - строки лежат сверху вниз
    }

    print_color("Top left:    ", 0, 0);
    print_color("Top right:   ", width - 1, 0);
    print_color("Bottom left: ", 0, height - 1);
    print_color("Bottom right:", width - 1, height - 1);

    return 0;
}
