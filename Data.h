#pragma once

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <limits>

#include "Language.h"
// столбец таблицы
class Column
{
public:
    std::string name;
    std::string unit;
    std::string operationHistory = translate("history_original"); // история преобразований для записи в тхт
    std::vector<double> values;

    double getMin() const
    {
        if (values.empty())
            return 0.0;

        return *std::min_element(values.begin(), values.end());
    }

    double getMax() const
    {
        if (values.empty())
            return 0.0;

        return *std::max_element(values.begin(), values.end());
    }
};
// конкретный файл
class DataFile
{
private:
    std::string fileName;
    std::vector<Column> columns;

public:
    bool load(const std::string& path)
    {   // очистка старых данных
        columns.clear();
        fileName.clear();
        // открываем поток для чтения
        std::ifstream file(std::filesystem::u8path(path));

        if (!file.is_open())
        {
            std::cout << "Ошибка открытия файла" << std::endl;
            return false;
        }

        fileName = path;

        std::string nameLine;
        std::string unitLine;
        std::string line;

        if (!std::getline(file, nameLine))
            return false;

        if (!std::getline(file, unitLine))
            return false;

        // создание потоков для разбора строк
        std::stringstream names(nameLine);
        std::stringstream units(unitLine);

        std::string name;
        std::string unit;
        // читаем названия и ед изм
        while (names >> name)
        {
            Column column;
            column.name = name;

            if (units >> unit)
                column.unit = unit;

            columns.push_back(column);
        }

        if (columns.empty())
            return false;

       // чтение данных и истории операций (опционально)
        bool firstDataLine = true;

        while (std::getline(file, line))
        {
            if (line.empty())
                continue;

            // проверяем первую строку после заголовков
            if (firstDataLine)
            {
                firstDataLine = false;

                std::stringstream check(line);
                double testValue;

                // если строка не начинается с числа считаем её строкой истории операций
                if (!(check >> testValue))
                {
                    std::stringstream operations(line);
                    std::string operation;

                    for (Column& column : columns)
                    {
                        if (!std::getline(operations, operation, '\t'))
                            break;

                        column.operationHistory = operation;
                    }

                    continue;
                }
            }

            // чиаем числовые значения
            std::stringstream row(line);

            double value;
            std::size_t index = 0;

            while (row >> value && index < columns.size())
            {
                columns[index].values.push_back(value);
                ++index;
            }
        }

        file.close();
        return true;
    }

    const std::vector<Column>& getColumns() const
    {
        return columns; // возвращаем список всех столбцов без копирования и изменения
    }

    const std::string& getFileName() const
    {
        return fileName;
    }
    // сохраняем полученные столбцы в тхт
    bool saveAs(
        const std::string& path,
        const std::vector<Column>& columnsToSave
    ) const
    {
        if (columnsToSave.empty())
            return false;

        std::size_t rowCount = columnsToSave[0].values.size();

        // проверяем одинаковость количества значений
        for (const Column& column : columnsToSave)
        {
            if (column.values.size() != rowCount)
            {
                std::cout
                    << "Ошибка: количество значений в столбцах не совпадает"
                    << std::endl;

                return false;
            }
        }
        
        std::ofstream file(std::filesystem::u8path(path));

        if (!file.is_open())
        {
            std::cout << "Ошибка создания файла" << std::endl;
            return false;
        }

        // 1 строка названия столбцов
        for (std::size_t i = 0; i < columnsToSave.size(); ++i)
        {
            if (i > 0)
                file << '\t';

            file << columnsToSave[i].name;
        }

        file << '\n';

        // 2 строка единицы измерения
        for (std::size_t i = 0; i < columnsToSave.size(); ++i)
        {
            if (i > 0)
                file << '\t';

            file << columnsToSave[i].unit;
        }

        file << '\n';

        // 3 строка история операций
        for (std::size_t i = 0; i < columnsToSave.size(); ++i)
        {
            if (i > 0)
                file << '\t';

            std::string history = columnsToSave[i].operationHistory;

            // перевод исходных данных
            if (history == "Исходные данные" ||
                history == "Original data")
            {
                history = translate("history_original");
            }

            file << history;
        }

        file << '\n';

        file << std::setprecision(
            std::numeric_limits<double>::max_digits10
        );

        for (std::size_t row = 0; row < rowCount; ++row)
        {
            for (std::size_t col = 0; col < columnsToSave.size(); ++col)
            {
                if (col > 0)
                    file << '\t';

                file << columnsToSave[col].values[row];
            }

            file << '\n';
        }

        file.close();
        return true;
    }
    // вывод в консоль инфы о файле
    void printInfo() const
    {
        std::cout << "Файл: " << fileName << std::endl;

        for (const Column& column : columns)
        {
            std::cout << column.name  << " (" << column.unit << ")"  << ", min = " << column.getMin()   << ", max = " << column.getMax() << std::endl;
        }
    }
};
