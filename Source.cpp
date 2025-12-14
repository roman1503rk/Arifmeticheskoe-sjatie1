#include <iostream>
#include <fstream>
#include <vector>
#include <map>
#include <string>
#include <chrono>

using namespace std;

// Константы для арифметического кодирования
const unsigned int BITS = 32;
const unsigned long long MAX_VALUE = (1ULL << BITS) - 1;
const unsigned long long HALF = MAX_VALUE / 2 + 1;
const unsigned long long QUARTER = HALF / 2;
const unsigned long long THREE_QUARTERS = QUARTER * 3;

class ArithmeticEncoder
{
private:
    map<unsigned char, unsigned int> frequencies;
    vector<unsigned int> cumulative_freq;

    // Построение таблицы частот
    void buildFrequencyTable(const string& data)
    {
        frequencies.clear();
        for (char ch : data)
        {
            frequencies[(unsigned char)ch]++;
        }

        // Создаем кумулятивные частоты
        cumulative_freq.clear();
        cumulative_freq.push_back(0);
        unsigned int sum = 0;
        for (const auto& entry : frequencies)
        {
            sum += entry.second;
            cumulative_freq.push_back(sum);
        }
    }

    // Запись битов в файл
    void writeBitsToFile(const string& bits, ofstream& out)
    {
        // Дополняем до целого числа байтов
        string padded_bits = bits;
        while (padded_bits.length() % 8 != 0)
        {
            padded_bits += '0';
        }

        // Конвертируем биты в байты
        for (size_t i = 0; i < padded_bits.length(); i += 8)
        {
            unsigned char byte = 0;
            for (int j = 0; j < 8; j++)
            {
                byte = (byte << 1) | (padded_bits[i + j] - '0');
            }
            out.put(byte);
        }
    }

    // Чтение битов из файла
    string readBitsFromFile(ifstream& in)
    {
        string bits;
        unsigned char byte;
        while (in.get((char&)byte))
        {
            // Преобразуем байт в 8 битов
            for (int i = 7; i >= 0; i--)
            {
                bits += ((byte >> i) & 1) ? '1' : '0';
            }
        }
        return bits;
    }

public:
    // Функция сжатия
    void compress(const string& input_filename, const string& output_filename)
    {
        auto start_time = chrono::high_resolution_clock::now();

        // Чтение исходного файла
        ifstream input_file(input_filename, ios::binary);
        if (!input_file.is_open())
        {
            cerr << "Error: ne mogu otkrit file" << input_filename << endl;
            return;
        }

        string data((istreambuf_iterator<char>(input_file)),
            istreambuf_iterator<char>());
        input_file.close();

        size_t original_size = data.size();
        cout << "Razmer ishodnogo file: " << original_size << " bait" << endl;

        // Построение таблицы частот
        buildFrequencyTable(data);
        cout << "Unical simvols: " << frequencies.size() << endl;

        // Процесс арифметического кодирования
        unsigned long long low = 0;
        unsigned long long high = MAX_VALUE;
        int pending_bits = 0;
        string encoded_bits;

        for (char ch : data)
        {
            int symbol = (unsigned char)ch;
            unsigned long long range = high - low + 1;

            // Поиск символа в таблице
            auto it = frequencies.begin();
            int position = 0;
            for (; it != frequencies.end(); ++it, ++position)
            {
                if (it->first == symbol)
                {
                    // Сужаем интервал для текущего символа
                    high = low + (range * cumulative_freq[position + 1]) / cumulative_freq.back() - 1;
                    low = low + (range * cumulative_freq[position]) / cumulative_freq.back();
                    break;
                }
            }

            // Нормализация интервала
            while (true)
            {
                if (high < HALF)
                {
                    encoded_bits += '0';
                    for (; pending_bits > 0; pending_bits--)
                    {
                        encoded_bits += '1';
                    }
                }
                else if (low >= HALF)
                {
                    encoded_bits += '1';
                    for (; pending_bits > 0; pending_bits--)
                    {
                        encoded_bits += '0';
                    }
                    low -= HALF;
                    high -= HALF;
                }
                else if (low >= QUARTER && high < THREE_QUARTERS)
                {
                    pending_bits++;
                    low -= QUARTER;
                    high -= QUARTER;
                }
                else
                {
                    break;
                }

                low <<= 1;
                high = (high << 1) | 1;
            }
        }

        // Завершение кодирования
        pending_bits++;
        if (low < QUARTER)
        {
            encoded_bits += '0';
            for (; pending_bits > 0; pending_bits--)
            {
                encoded_bits += '1';
            }
        }
        else
        {
            encoded_bits += '1';
            for (; pending_bits > 0; pending_bits--)
            {
                encoded_bits += '0';
            }
        }

        // Запись сжатого файла
        ofstream output_file(output_filename, ios::binary);

        // Размер исходных данных
        unsigned int data_size = data.size();
        output_file.write((char*)&data_size, sizeof(data_size));

        // Количество уникальных символов
        unsigned int unique_count = frequencies.size();
        output_file.write((char*)&unique_count, sizeof(unique_count));

        // Таблица частот
        for (const auto& entry : frequencies)
        {
            output_file.put(entry.first);
            output_file.write((char*)&entry.second, sizeof(entry.second));
        }

        // Закодированные данные
        writeBitsToFile(encoded_bits, output_file);
        output_file.close();

        // Вывод статистики
        auto end_time = chrono::high_resolution_clock::now();
        auto duration = chrono::duration_cast<chrono::milliseconds>(end_time - start_time);

        ifstream check_file(output_filename, ios::binary | ios::ate);
        size_t compressed_size = check_file.tellg();
        check_file.close();

        double compression_ratio = (1.0 - (double)compressed_size / original_size) * 100.0;

        cout << "Sjatiy razmer: " << compressed_size << " bait" << endl;
        cout << "Koafficient cjatiya: " << compression_ratio << "%" << endl;
        cout << "Vremya vypolnenya: " << duration.count() << " ms" << endl;
    }

    // Функция распаковки
    void decompress(const string& input_filename, const string& output_filename)
    {
        auto start_time = chrono::high_resolution_clock::now();

        ifstream input_file(input_filename, ios::binary);
        if (!input_file.is_open())
        {
            cerr << "Error: ne mogu otkrit file" << input_filename << endl;
            return;
        }

        // Чтение заголовка
        unsigned int original_size;
        input_file.read((char*)&original_size, sizeof(original_size));

        unsigned int unique_count;
        input_file.read((char*)&unique_count, sizeof(unique_count));

        // Восстановление таблицы частот
        frequencies.clear();
        for (unsigned int i = 0; i < unique_count; i++)
        {
            unsigned char symbol;
            unsigned int freq;
            input_file.get((char&)symbol);
            input_file.read((char*)&freq, sizeof(freq));
            frequencies[symbol] = freq;
        }

        // Создание кумулятивных частот
        cumulative_freq.clear();
        cumulative_freq.push_back(0);
        unsigned int sum = 0;
        for (const auto& entry : frequencies)
        {
            sum += entry.second;
            cumulative_freq.push_back(sum);
        }

        // Чтение закодированных битов
        string encoded_bits = readBitsFromFile(input_file);
        input_file.close();

        // Процесс декодирования
        unsigned long long low = 0;
        unsigned long long high = MAX_VALUE;
        unsigned long long value = 0;
        size_t bit_position = 0;

        // Инициализация значения
        for (int i = 0; i < BITS && bit_position < encoded_bits.length(); i++)
        {
            value = (value << 1) | (encoded_bits[bit_position++] - '0');
        }

        string decoded_data;
        decoded_data.reserve(original_size);

        while (decoded_data.length() < original_size)
        {
            unsigned long long range = high - low + 1;
            unsigned long long scaled_value = ((value - low + 1) * cumulative_freq.back() - 1) / range;

            // Поиск символа
            int position = 0;
            for (position = 0; position < cumulative_freq.size() - 1; position++)
            {
                if (scaled_value < cumulative_freq[position + 1])
                {
                    break;
                }
            }

            // Получение символа
            auto it = frequencies.begin();
            for (int i = 0; i < position; i++) ++it;
            decoded_data += (char)it->first;

            // Обновление интервала
            high = low + (range * cumulative_freq[position + 1]) / cumulative_freq.back() - 1;
            low = low + (range * cumulative_freq[position]) / cumulative_freq.back();

            // Нормализация
            while (true)
            {
                if (high < HALF)
                {
                }
                else if (low >= HALF)
                {
                    low -= HALF;
                    high -= HALF;
                    value -= HALF;
                }
                else if (low >= QUARTER && high < THREE_QUARTERS)
                {
                    low -= QUARTER;
                    high -= QUARTER;
                    value -= QUARTER;
                }
                else
                {
                    break;
                }

                low <<= 1;
                high = (high << 1) | 1;
                value <<= 1;
                if (bit_position < encoded_bits.length())
                {
                    value |= (encoded_bits[bit_position++] - '0');
                }
            }
        }

        // Запись распакованных данных
        ofstream output_file(output_filename, ios::binary);
        output_file.write(decoded_data.c_str(), decoded_data.length());
        output_file.close();

        auto end_time = chrono::high_resolution_clock::now();
        auto duration = chrono::duration_cast<chrono::milliseconds>(end_time - start_time);

        cout << "Vosstanovleno simvols: " << decoded_data.length() << endl;
        cout << "Vremya vypolnenya: " << duration.count() << " ms" << endl;

        if (decoded_data.length() == original_size)
        {
            cout << "File vosstanovlen!" << endl;
        }
        else
        {
            cout << "Error! razmer ne sovpadaet" << endl;
        }
    }
};

// Главная функция с меню
int main()
{
    cout << endl;

    ArithmeticEncoder encoder;
    int choice;

    do
    {
        cout << "1. Packejd file" << endl;
        cout << "2. Unpacking file" << endl;
        cout << "3. Exit" << endl;
        cout << "Choose action (1-3): ";
        cin >> choice;
        cin.ignore(); // Очистка буфера

        if (choice == 1 || choice == 2)
        {
            string input_file, output_file;

            cout << "Choose name 1 file: ";
            getline(cin, input_file);

            cout << "Choose name 2 file: ";
            getline(cin, output_file);

            if (choice == 1) {
                encoder.compress(input_file, output_file);
            }
            else {
                encoder.decompress(input_file, output_file);
            }

            cout << endl;
        }
        else if (choice != 3)
        {
            cout << "Wrong solve!" << endl << endl;
        }

    } while (choice != 3);

    return 0;
}