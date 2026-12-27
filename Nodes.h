#pragma once
#include <algorithm>
#include <vector>
#include <string>
#include <iostream>
#include <clocale> 
#include "Data.h"
#include <chrono>
#include <sstream> 

struct Signal {
    std::vector<double> time;
    std::vector<double> values;
    std::string name;
    std::string unit;
    std::string sourceFileId; // Файл, из которого получен сигнал
    std::string operationHistory = "Исходные данные"; // история преобразований
    double executionTimeMs = 0.0; // время последнего вычисления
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
// абстрактны базовый класс для вычислительных узлов
class Node {
public:
    virtual bool compute() = 0;

    virtual ~Node() = default;
};


// преобразуем датафайл в сигнал
class DataNode : public Node
{
private:
    std::vector<Signal> outputs;

    // сигнал времени
    Signal timeOutput;

public:
    bool load(
        const DataFile& file,
        const std::string& sourceFileId = ""
    ) 
    {
        outputs.clear();
        timeOutput = Signal{};

        const std::vector<Column>& columns = file.getColumns(); 
        // время перв столб
        if (columns.size() < 2)
            return false;

        const std::vector<double>& time = columns[0].values;

        // формируем отдельный выход времени
        timeOutput.values = time;
        timeOutput.time = time;
        timeOutput.name = columns[0].name;
        timeOutput.unit = columns[0].unit;
        timeOutput.sourceFileId = sourceFileId;

        // загружаем остальные столбцы
        for (std::size_t i = 1; i < columns.size(); ++i)
        {
            if (columns[i].values.size() != time.size())
            {
                outputs.clear();
                timeOutput = Signal{};
                return false;
            }

            Signal signal;

            signal.time = time;
            signal.values = columns[i].values;
            signal.name = columns[i].name;
            signal.unit = columns[i].unit;
            signal.sourceFileId = sourceFileId;
            signal.operationHistory = columns[i].operationHistory;
            outputs.push_back(signal);
        }

        return true;
    }
    // проверяем сущетвование сигналов и согласованность размеров
    bool compute() override
    {
        if (outputs.empty() || timeOutput.values.empty())
            return false;

        for (const Signal& signal : outputs)
        {
            if (signal.time.empty() || signal.time.size() != signal.values.size())
            {
                return false;
            }
        }

        return true;
    }

    const Signal& getTimeOutput() const
    {
        return timeOutput;
    }

    const std::vector<Signal>& getOutputs() const
    {
        return outputs;
    }

    const Signal& getOutput(std::size_t index) const
    {
        return outputs.at(index);
    }

    std::size_t getOutputsCount() const
    {
        return outputs.size();
    }
};



class MultiplyNode : public Node {
private:
    Signal input;
    Signal output;
    double factor;

public:
    MultiplyNode(double k = 1.0): factor(k) {
    }

    void setInput(const Signal& signal) {
        input = signal;
    }

    void setFactor(double k) {
        factor = k;
    }
    const Signal& getOutput() const {
        return output;
    }

    bool compute() override
    {
        // запоминаем время начала вычислений
        auto start = std::chrono::steady_clock::now();

        if (input.time.size() != input.values.size()) {
            std::cout << "Ошибка: размеры массивов не совпадают"
                << std::endl;
            return false;
        }

        output.time = input.time;
        output.values.resize(input.values.size());

        output.name = input.name + "_multiplied";
        output.unit = input.unit;
        output.sourceFileId = input.sourceFileId;

        std::ostringstream factorText;
        factorText << factor;

        output.operationHistory = input.operationHistory +  " -> " + translate("history_multiply") +  " (" + factorText.str() + ")";

        for (std::size_t i = 0; i < input.values.size(); ++i) {
            output.values[i] = input.values[i] * factor;
        }

        // запоминаем время окончания вычислений
        auto end = std::chrono::steady_clock::now();

        // переводим разницу в миллисекунды
        output.executionTimeMs = std::chrono::duration<double, std::milli>(end - start).count();

        return true;
    }
};

class DivideNode : public Node
{
private:
    Signal input1;
    Signal input2;
    Signal output;

public:
    void setInputs(const Signal& first, const Signal& second)
    {
        input1 = first;
        input2 = second;
    }

    const Signal& getOutput() const
    {
        return output;
    }

    bool compute() override
    {
        auto start = std::chrono::steady_clock::now();

        if (input1.time.size() != input2.time.size())
            return false;

        if (input1.values.size() != input2.values.size())
            return false;

        if (input1.time.size() != input1.values.size() ||
            input2.time.size() != input2.values.size())
            return false;

        if (input1.time != input2.time)
            return false;

        if (input1.sourceFileId != input2.sourceFileId)
            return false;

        if (input1.values.empty())
            return false;

        // проверяемна нулевой делитель
        for (double value : input2.values)
        {
            if (value == 0.0)
                return false;
        }

        output.time = input1.time;
        output.values.resize(input1.values.size());

        output.name = input1.name + "_divided_by_" + input2.name;
        output.unit = input1.unit + "/" + input2.unit;
        output.sourceFileId = input1.sourceFileId;

        output.operationHistory =
            translate("history_divide") +  ": (" + input1.operationHistory +  ") / (" + input2.operationHistory + ")";

        for (std::size_t i = 0; i < input1.values.size(); ++i)
        {
            output.values[i] = input1.values[i] / input2.values[i];
        }

        auto end = std::chrono::steady_clock::now();

        output.executionTimeMs =
            std::chrono::duration<double, std::milli>(end - start).count();

        return true;
    }
};

class SumNode : public Node
{
private:
    Signal input1;
    Signal input2;
    Signal output;

public:
    void setInputs(const Signal& first, const Signal& second)
    {
        input1 = first;
        input2 = second;
    }

    const Signal& getOutput() const
    {
        return output;
    }

    bool compute() override
    {
        auto start = std::chrono::steady_clock::now();
        // одинаково ли кол-во точек
        if (input1.time.size() != input2.time.size())
            return false;
        
        if (input1.values.size() != input2.values.size())
            return false;

        if (input1.time.size() != input1.values.size() ||
            input2.time.size() != input2.values.size())
            return false;
        // совпадание времени
        if (input1.time != input2.time)
            return false;

        if (input1.unit != input2.unit)
            return false;
        // один ли исходный файл
        if (input1.sourceFileId != input2.sourceFileId)
            return false;

        output.time = input1.time;
        output.values.resize(input1.values.size());

        output.name = input1.name + "_plus_" + input2.name;
        output.unit = input1.unit;
        output.sourceFileId = input1.sourceFileId;

        output.operationHistory = translate("history_sum") + ": (" + input1.operationHistory + ") + (" + input2.operationHistory + ")";

        for (std::size_t i = 0; i < input1.values.size(); ++i)
        {
            output.values[i] = input1.values[i] + input2.values[i];
        }

        auto end = std::chrono::steady_clock::now();

        output.executionTimeMs = std::chrono::duration<double, std::milli>(end - start).count();

        return true;
    }
};

class SubtractNode : public Node
{
private:
    Signal input1;
    Signal input2;
    Signal output;

public:
    void setInputs(const Signal& first, const Signal& second)
    {
        input1 = first;
        input2 = second;
    }

    const Signal& getOutput() const
    {
        return output;
    }

    bool compute() override
    {
        auto start = std::chrono::steady_clock::now();

        if (input1.time.size() != input2.time.size())
            return false;

        if (input1.values.size() != input2.values.size())
            return false;

        if (input1.time.size() != input1.values.size() ||
            input2.time.size() != input2.values.size())
            return false;

        if (input1.time != input2.time)
            return false;

        if (input1.unit != input2.unit)
            return false;

        if (input1.sourceFileId != input2.sourceFileId)
            return false;

        output.time = input1.time;
        output.values.resize(input1.values.size());

        output.name = input1.name + "_minus_" + input2.name;
        output.unit = input1.unit;
        output.sourceFileId = input1.sourceFileId;

        output.operationHistory = translate("history_subtract") +
            ": (" + input1.operationHistory +
            ") - (" + input2.operationHistory + ")";

        for (std::size_t i = 0; i < input1.values.size(); ++i)
        {
            output.values[i] =  input1.values[i] - input2.values[i];
        }

        auto end = std::chrono::steady_clock::now();

        output.executionTimeMs = std::chrono::duration<double, std::milli>(end - start).count();

        return true;
    }
};

// методом трапеций
class IntegralNode : public Node
{
private:
    Signal input;
    Signal output;

public:
    void setInput(const Signal& signal)
    {
        input = signal;
    }

    const Signal& getOutput() const
    {
        return output;
    }

    bool compute() override
    {
        auto start = std::chrono::steady_clock::now();

        if (input.time.size() != input.values.size())
            return false;

        if (input.values.empty())
            return false;

        output.time = input.time;
        output.values.resize(input.values.size());

        output.name = input.name + "_integral";
        output.unit = input.unit + "*time";
        output.sourceFileId = input.sourceFileId;

        output.operationHistory = input.operationHistory +
            " -> " + translate("history_integral");

        output.values[0] = 0.0;

        for (std::size_t i = 1; i < input.values.size(); ++i)
        {
            double dt = input.time[i] - input.time[i - 1];

            double area = (input.values[i - 1] + input.values[i])  / 2.0 * dt;

            output.values[i] = output.values[i - 1] + area;
        }

        auto end = std::chrono::steady_clock::now();

        output.executionTimeMs = std::chrono::duration<double, std::milli>(end - start).count();

        return true;
    }
};


class AverageNode : public Node
{
private:
    Signal input;
    double average = 0.0;
    bool hasResult = false;
    double executionTimeMs = 0.0;

public:
    void setInput(const Signal& signal)
    {
        input = signal;
        hasResult = false;
    }

    double getAverage() const
    {
        return average;
    }

    double getExecutionTimeMs() const
    {
        return executionTimeMs;
    }

    bool compute() override
    {
        auto start = std::chrono::steady_clock::now();

        if (input.values.empty())
        {
            hasResult = false;
            return false;
        }

        double sum = 0.0;

        for (double value : input.values)
        {
            sum += value;
        }

        average = sum / input.values.size();

        auto end = std::chrono::steady_clock::now();

        executionTimeMs = std::chrono::duration<double, std::milli>(
                end - start
            ).count();

        hasResult = true;

        return true;
    }

    bool hasValidResult() const
    {
        return hasResult;
    }
};
