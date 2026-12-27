#pragma once

#include "imgui.h"
#include "ImNodeFlow.h"
#include "Nodes.h"
#include "Data.h"
#include <algorithm>
#include <queue>
#include <unordered_set>
#include "Language.h"
#include <cstdio>
#include <cmath>
#include "tinyfiledialogs.h"
#include <mgl2/mgl.h>
#include "D:\engOOP\json-develop\single_include\nlohmann\json.hpp"

#include <fstream>
using json = nlohmann::json;
// для цветов красиви
inline std::shared_ptr<ImFlow::NodeStyle> createNodeStyle(ImU32 headerColor)
{
    auto style = std::make_shared<ImFlow::NodeStyle>(headerColor, ImColor(255, 255, 255, 255), 6.5f);

    // цвет тела узла берём из текущей темы
    style->bg = ImGui::ColorConvertFloat4ToU32(ImGui::GetStyle().Colors[ImGuiCol_WindowBg]);

    return style;
}
// запрет на циклическую связь
inline std::function<bool(ImFlow::Pin*, ImFlow::Pin*)>
SameTypeNoCycles()
{
    return [](ImFlow::Pin* out, ImFlow::Pin* in)
        {
            // проверяем существование портов
            if (!out || !in)
                return false;

            // проверяем типы портов
            if (out->getType() != ImFlow::PinType_Output || in->getType() != ImFlow::PinType_Input)
                return false;

            if (out->getDataType() != in->getDataType())
                return false;

            ImFlow::BaseNode* source = out->getParent();
            ImFlow::BaseNode* target = in->getParent();

            if (!source || !target)
                return false;

            // запрещаем соединение узла с самим собой
            if (source == target)
                return false;

            ImFlow::ImNodeFlow* handler = source->getHandler();

            if (!handler || target->getHandler() != handler)
                return false;

            // ищем путь от target обратно к source
            std::queue<ImFlow::BaseNode*> nodesToVisit;
            std::unordered_set<ImFlow::BaseNode*> visited;

            nodesToVisit.push(target);
            visited.insert(target);

            while (!nodesToVisit.empty())
            {
                ImFlow::BaseNode* current = nodesToVisit.front();
                nodesToVisit.pop();

                if (current == source)
                    return false;

                for (const auto& weakLink : handler->getLinks())
                {
                    auto link = weakLink.lock();

                    if (!link)
                        continue;

                    ImFlow::BaseNode* from = link->left()->getParent();

                    ImFlow::BaseNode* to = link->right()->getParent();

                    if (from == current && visited.insert(to).second)
                        nodesToVisit.push(to);
                }
            }

            return true;
        };
}

class VisualDataNode : public ImFlow::BaseNode
{
public:
    VisualDataNode( // конструктор
        const Signal& timeSignal,
        const std::vector<Signal>& signals)
    {
        setTitle("Data Node");
        setStyle(createNodeStyle(IM_COL32(56, 189, 248, 255)));

        // сохраняем временной сигнал
        m_timeOutput = timeSignal;

        // отдельный выход для времени
        addOUT<Signal>("Time")->behaviour([this]()
            {
                return m_timeOutput;
            });

        // сохраняем остальные сигналы
        m_outputs = signals;

        // создаем отдельный выход для каждого сигнала
        for (std::size_t i = 0; i < m_outputs.size(); ++i)
        {
            addOUT<Signal>(m_outputs[i].name)->behaviour([this, i]()
                {
                    return m_outputs[i];
                });
        }
    }

    void draw() override
    {
        setTitle(translate("data_node"));

        ImGui::Separator();
        // информация о временном столбце
        ImGui::Text("%s", translate("time_column").c_str());

        ImGui::Text("%s: %s", translate("unit").c_str(), m_timeOutput.unit.c_str());

        ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(m_timeOutput.values.size()));

        ImGui::Text("%s: %.4f", translate("minimum").c_str(), m_timeOutput.getMin());
        ImGui::Text("%s: %.4f", translate("maximum").c_str(), m_timeOutput.getMax());

        // информация об остальных столбцах
        for (const Signal& signal : m_outputs)
        {
            ImGui::Separator();

            ImGui::Text("%s: %s", translate("signal").c_str(), signal.name.c_str());

            ImGui::Text("%s: %s", translate("unit").c_str(), signal.unit.c_str());

            ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(signal.values.size()));

            ImGui::Text("%s: %.4f", translate("minimum").c_str(), signal.getMin());
            ImGui::Text("%s: %.4f", translate("maximum").c_str(), signal.getMax());
        }
    }
private:
    Signal m_timeOutput;
    std::vector<Signal> m_outputs;
};


class VisualMultiplyNode : public ImFlow::BaseNode
{
public:
    VisualMultiplyNode(double factor = 2.0) : m_factor(factor)
    {
        setTitle("Multiply Node");
        setStyle(createNodeStyle(IM_COL32(245, 158, 11, 255)));

        addIN<Signal>("In", Signal{}, SameTypeNoCycles() );
        addOUT<Signal>("Out")->behaviour([this]()
            {
                Signal input = getInVal<Signal>("In");

                mNode.setInput(input);
                mNode.setFactor(m_factor);

                if (!mNode.compute())
                    return Signal{};

                return mNode.getOutput();
            });

    }
    void setFactor(double factor) {
        m_factor = factor;
    }
    double getFactor() const
    {
        return m_factor;
    }

    bool getExportSignal(Signal& result)
    {
        Signal input = getInVal<Signal>("In");

        mNode.setInput(input);
        mNode.setFactor(m_factor);

        if (!mNode.compute())
            return false;

        result = mNode.getOutput();
        return true;
    }

    void getInputSignals(std::vector<Signal>& inputs)
    {
        inputs.push_back(getInVal<Signal>("In"));
    }

    void draw() override
    {
        setTitle(translate("multiply_node"));
        ImGui::Text("%s:", translate("multiplication_factor").c_str());

        ImGui::SetNextItemWidth(120.f);
        ImGui::InputDouble("##Factor", &m_factor);
        if (ImGui::Button(translate("export_node").c_str()))
        {
            const char* filters[] = { "*.json" };

            const char* filePath = tinyfd_saveFileDialog(translate("export_node").c_str(), "multiply_node.json", 1, filters, translate("json_files").c_str());

            if (filePath != nullptr)
            {
                json data;

                data["format_version"] = 1;
                data["node"]["type"] = "MultiplyNode";
                data["node"]["parameters"]["factor"] = m_factor;

                std::ofstream file(filePath);

                if (file.is_open())
                {
                    file << data.dump(4);
                    file.close();

                    tinyfd_messageBox(
                        translate("export").c_str(), translate("node_exported_successfully").c_str(), "ok", "info", 1);
                }
                else
                {
                    tinyfd_messageBox(translate("export_error").c_str(), translate("cannot_save_file").c_str(), "ok", "error", 1);
                }
            }
        }
        ImGui::Separator();

        Signal input = getInVal<Signal>("In");

        mNode.setInput(input);
        mNode.setFactor(m_factor);

        if (mNode.compute())
        {
            const Signal& result = mNode.getOutput();

            ImGui::Text("%s: %s", translate("result").c_str(), result.name.c_str());

            ImGui::Text("%s: %s", translate("unit").c_str(), result.unit.c_str());

            ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(result.values.size()));
           
            ImGui::Text("%s: %.4f", translate("minimum").c_str(), result.getMin());
            ImGui::Text("%s: %.4f", translate("maximum").c_str(), result.getMax());
        }
        else
        {
            ImGui::Text("%s",
                translate("waiting_input").c_str());
        }
    }

private:
    MultiplyNode mNode;
    double m_factor = 2.0;
};

class VisualDivideNode : public ImFlow::BaseNode
{
public:
    VisualDivideNode()
    {
        setTitle(translate("divide_node"));
        setStyle(createNodeStyle(IM_COL32(20, 160, 180, 255)));

        addIN<Signal>("A", Signal{}, SameTypeNoCycles());

        addIN<Signal>("B", Signal{}, SameTypeNoCycles());

        addOUT<Signal>("Out")->behaviour([this]()
            {
                Signal inputA = getInVal<Signal>("A");
                Signal inputB = getInVal<Signal>("B");

                mNode.setInputs(inputA, inputB);

                if (!mNode.compute())
                    return Signal{};

                return mNode.getOutput();
            });
    }

    bool getExportSignal(Signal& result)
    {
        Signal inputA = getInVal<Signal>("A");
        Signal inputB = getInVal<Signal>("B");

        mNode.setInputs(inputA, inputB);

        if (!mNode.compute())
            return false;

        result = mNode.getOutput();
        return true;
    }

    void getInputSignals(std::vector<Signal>& inputs)
    {
        inputs.push_back(getInVal<Signal>("A"));
        inputs.push_back(getInVal<Signal>("B"));
    }

    void draw() override
    {
        setTitle(translate("divide_node"));
        Signal inputA = getInVal<Signal>("A");
        Signal inputB = getInVal<Signal>("B");

        mNode.setInputs(inputA, inputB);

        if (mNode.compute())
        {
            const Signal& result = mNode.getOutput();

            ImGui::Text("%s: %s", translate("result").c_str(), result.name.c_str());

            ImGui::Text("%s: %s", translate("unit").c_str(), result.unit.c_str());

            ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(result.values.size()));

            ImGui::Text("%s: %.4f", translate("minimum").c_str(), result.getMin());

            ImGui::Text("%s: %.4f", translate("maximum").c_str(),  result.getMax());
        }
        else
        {
            ImGui::Text("%s", translate("waiting_signals").c_str());
        }
    }

private:
    DivideNode mNode;
};



class VisualSumNode : public ImFlow::BaseNode
{
public:
    VisualSumNode()
    {
        setTitle("Sum Node");
        setStyle(createNodeStyle(IM_COL32(168, 85, 247, 255)));

        addIN<Signal>(
            "A",
            Signal{},
            SameTypeNoCycles()
        );

        addIN<Signal>(
            "B",
            Signal{},
            SameTypeNoCycles()
        );

        addOUT<Signal>("Out")->behaviour([this]()
            {
                Signal inputA = getInVal<Signal>("A");
                Signal inputB = getInVal<Signal>("B");

                mNode.setInputs(inputA, inputB);

                if (!mNode.compute())
                    return Signal{};

                return mNode.getOutput();
            });
    }

    bool getExportSignal(Signal& result)
    {
        Signal inputA = getInVal<Signal>("A");
        Signal inputB = getInVal<Signal>("B");

        mNode.setInputs(inputA, inputB);

        if (!mNode.compute())
            return false;

        result = mNode.getOutput();
        return true;
    }

    void getInputSignals(std::vector<Signal>& inputs)
    {
        inputs.push_back(getInVal<Signal>("A"));
        inputs.push_back(getInVal<Signal>("B"));
    }

    void draw() override
    {
        setTitle(translate("sum_node"));
        Signal inputA = getInVal<Signal>("A");
        Signal inputB = getInVal<Signal>("B");

        mNode.setInputs(inputA, inputB);

        if (mNode.compute())
        {
            const Signal& result = mNode.getOutput();

            ImGui::Text("%s: %s", translate("result").c_str(), result.name.c_str());

            ImGui::Text("%s: %s", translate("unit").c_str(), result.unit.c_str());

            ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(result.values.size()));


            ImGui::Text("%s: %.4f", translate("minimum").c_str(), result.getMin());
            ImGui::Text("%s: %.4f", translate("maximum").c_str(), result.getMax());
        }
        else
        {
            ImGui::Text("%s", translate("waiting_signals").c_str());
        }
    }

private:
    SumNode mNode;
};


class VisualSubtractNode : public ImFlow::BaseNode
{
public:
    VisualSubtractNode()
    {
        setTitle(translate("subtract_node"));
        setStyle(createNodeStyle(IM_COL32(220, 120, 60, 255)));

        addIN<Signal>("A", Signal{}, SameTypeNoCycles());

        addIN<Signal>("B",Signal{}, SameTypeNoCycles());

        addOUT<Signal>("Out")->behaviour([this]()
            {
                Signal inputA = getInVal<Signal>("A");
                Signal inputB = getInVal<Signal>("B");

                mNode.setInputs(inputA, inputB);

                if (!mNode.compute())
                    return Signal{};

                return mNode.getOutput();
            });
    }

    bool getExportSignal(Signal& result)
    {
        Signal inputA = getInVal<Signal>("A");
        Signal inputB = getInVal<Signal>("B");

        mNode.setInputs(inputA, inputB);

        if (!mNode.compute())
            return false;

        result = mNode.getOutput();
        return true;
    }

    void getInputSignals(std::vector<Signal>& inputs)
    {
        inputs.push_back(getInVal<Signal>("A"));
        inputs.push_back(getInVal<Signal>("B"));
    }

    void draw() override
    {
        setTitle(translate("subtract_node"));
        Signal inputA = getInVal<Signal>("A");
        Signal inputB = getInVal<Signal>("B");

        mNode.setInputs(inputA, inputB);

        if (mNode.compute())
        {
            const Signal& result = mNode.getOutput();

            ImGui::Text("%s: %s", translate("result").c_str(), result.name.c_str());

            ImGui::Text("%s: %s", translate("unit").c_str(), result.unit.c_str());

            ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(result.values.size()));

            ImGui::Text("%s: %.4f", translate("minimum").c_str(), result.getMin());

            ImGui::Text("%s: %.4f", translate("maximum").c_str(), result.getMax());
        }
        else
        {
            ImGui::Text("%s", translate("waiting_signals").c_str());
        }
    }

private:
    SubtractNode mNode;
};


class VisualIntegralNode : public ImFlow::BaseNode
{
public:
    IntegralNode mNode;

    VisualIntegralNode()
    {
        setTitle("Integral Node");
        setStyle(createNodeStyle(IM_COL32(239, 68, 68, 255)));

        addIN<Signal>("In", Signal{}, SameTypeNoCycles());

        addOUT<Signal>("Out")->behaviour([this]()
            {
                Signal input = getInVal<Signal>("In");

                mNode.setInput(input);

                if (!mNode.compute())
                    return Signal{};

                return mNode.getOutput();
            });
    }

    bool getExportSignal(Signal& result)
    {
        Signal input = getInVal<Signal>("In");

        mNode.setInput(input);

        if (!mNode.compute())
            return false;

        result = mNode.getOutput();
        return true;
    }

    void getInputSignals(std::vector<Signal>& inputs)
    {
        inputs.push_back(getInVal<Signal>("In"));
    }

    void draw() override
    {
        setTitle(translate("integral_node"));
        Signal input = getInVal<Signal>("In");

        mNode.setInput(input);

        if (mNode.compute())
        {
            const Signal& result = mNode.getOutput();

            ImGui::Text("%s: %s", translate("result").c_str(), result.name.c_str());

            ImGui::Text("%s: %s", translate("unit").c_str(), result.unit.c_str());

            ImGui::Text("%s: %d", translate("total_values").c_str(), static_cast<int>(result.values.size()));

            ImGui::Text("%s: %.4f", translate("minimum").c_str(), result.getMin());
            ImGui::Text("%s: %.4f", translate("maximum").c_str(), result.getMax());
        }
        else
        {
            ImGui::Text("%s",
                translate("waiting_input").c_str());
        }
    }
};

class VisualAverageNode : public ImFlow::BaseNode
{
private:
    AverageNode mNode;

public:
    VisualAverageNode()
    {
        setTitle(translate("average_node"));
        setStyle(createNodeStyle(IM_COL32(16, 185, 129, 255)));

        addIN<Signal>("In", Signal{},  SameTypeNoCycles());
    }

    void draw() override
    {
        setTitle(translate("average_node"));
        Signal input = getInVal<Signal>("In");

        mNode.setInput(input);

        if (mNode.compute())
        {
            ImGui::Text("%s: %d",
                translate("total_values").c_str(),
                static_cast<int>(input.values.size()));

            ImGui::Text("Min: %.4f", input.getMin());
            ImGui::Text("Max: %.4f", input.getMax());


            ImGui::Text("%s: %.6f", translate("average_value").c_str(), mNode.getAverage());
        }
        else
        {
            ImGui::Text("%s", translate("no_data").c_str());
        }
    }
};

class VisualGraphNode : public ImFlow::BaseNode
{
public:
    VisualGraphNode()
    {
        setTitle(translate("graph_node"));
        setStyle(createNodeStyle(IM_COL32(170, 230, 100, 255)));

        // необязательный вход X
        addIN<Signal>("X", Signal{}, SameTypeNoCycles());

        // основной вход Y
        addIN<Signal>("Y", Signal{}, SameTypeNoCycles());
    }

    void draw() override
    {
        setTitle(translate("graph_node"));
        // получаем сигналы с двух входов
        Signal signalX = getInVal<Signal>("X");
        Signal signalY = getInVal<Signal>("Y");

        // получаем значения X и Y
        const std::vector<double>& sourceX = signalX.values;
        const std::vector<double>& sourceY = signalY.values;

        // проверяем входные данные
        if (sourceX.empty() ||sourceY.empty() ||sourceX.size() != sourceY.size())
        {
            ImGui::Text("%s",translate("waiting_input").c_str());

            return;
        }

        // убираем некорректные значения
        std::vector<double> xValues;
        std::vector<double> yValues;

        for (std::size_t i = 0; i < sourceX.size(); i++)
        {
            if (std::isfinite(sourceX[i]) && std::isfinite(sourceY[i]))
            {
                xValues.push_back(sourceX[i]);
                yValues.push_back(sourceY[i]);
            }
        }

        if (xValues.empty())
        {
            ImGui::Text("%s",translate("waiting_input").c_str());
            return;
        }

        // названия и единицы измерения осей
        std::string xName = signalX.name;
        std::string xUnit = signalX.unit;

        std::string yName = signalY.name;
        std::string yUnit = signalY.unit;

        ImGui::Text("%s: %s (%s)",translate("axis_x").c_str(),xName.c_str(), xUnit.c_str());

        ImGui::Text("%s: %s (%s)", translate("axis_y").c_str(), yName.c_str(), yUnit.c_str());

        ImGui::Separator();

        // размеры графика
        const float graphWidth = 340.0f;
        const float graphHeight = 250.0f;

        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 size(graphWidth, graphHeight);

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        const float leftMargin = 48.0f;
        const float bottomMargin = 48.0f;
        const float rightMargin = 8.0f;
        const float topMargin = 26.0f;

        ImVec2 plotMin(pos.x + leftMargin, pos.y + topMargin);

        ImVec2 plotMax(pos.x + graphWidth - rightMargin, pos.y + graphHeight - bottomMargin);

        float plotWidth = plotMax.x - plotMin.x;
        float plotHeight = plotMax.y - plotMin.y;

        // находим минимумы и максимумы
        double minX = xValues[0];
        double maxX = xValues[0];

        double minY = yValues[0];
        double maxY = yValues[0];

        for (std::size_t i = 1; i < xValues.size(); i++)
        {
            minX = (std::min)(minX, xValues[i]);
            maxX = (std::max)(maxX, xValues[i]);

            minY = (std::min)(minY, yValues[i]);
            maxY = (std::max)(maxY, yValues[i]);
        }

        // расширяем диапазон, если все значения одинаковые
        if (minX == maxX)
        {
            minX -= 1.0;
            maxX += 1.0;
        }

        if (minY == maxY)
        {
            minY -= 1.0;
            maxY += 1.0;
        }

        double xRange = maxX - minX;
        double yRange = maxY - minY;

        // цвета
        ImU32 backgroundColor = ImGui::GetColorU32(ImGuiCol_FrameBg);

        ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);

        ImU32 gridColor = IM_COL32(130, 130, 130, 90);
        ImU32 axisColor = IM_COL32(180, 180, 180, 255);

        // фон графика
        drawList->AddRectFilled(pos, ImVec2(pos.x + graphWidth, pos.y + graphHeight), backgroundColor
        );

        // сетка и числовые подписи
        for (int i = 0; i <= 4; i++)
        {
            float fraction = i / 4.0f;

            // горизонтальная сетка
            float y = plotMax.y - fraction * plotHeight;

            drawList->AddLine(ImVec2(plotMin.x, y), ImVec2(plotMax.x, y), gridColor);

            // значения Y
            double yValue = minY + fraction * (maxY - minY);

            char labelY[32];

            std::snprintf(labelY,  sizeof(labelY), "%.2f", yValue);

            ImVec2 textSizeY = ImGui::CalcTextSize(labelY);

            drawList->AddText(ImVec2(plotMin.x - textSizeY.x - 5.0f, y - textSizeY.y / 2.0f), textColor, labelY);

            // вертикальная сетка
            float x = plotMin.x + fraction * plotWidth;

            drawList->AddLine(ImVec2(x, plotMin.y), ImVec2(x, plotMax.y), gridColor);

            // значения X
            double xValue = minX + fraction * (maxX - minX);

            char labelX[32];

            std::snprintf(labelX, sizeof(labelX), "%.2f", xValue);

            ImVec2 textSizeX = ImGui::CalcTextSize(labelX);

            drawList->AddText(ImVec2(x - textSizeX.x / 2.0f, plotMax.y + 4.0f), textColor, labelX);
        }

        // ось Y
        drawList->AddLine(ImVec2(plotMin.x, plotMin.y), ImVec2(plotMin.x, plotMax.y), axisColor, 1.5f);

        // ось X
        drawList->AddLine(ImVec2(plotMin.x, plotMax.y), ImVec2(plotMax.x, plotMax.y), axisColor, 1.5f);

        // подпись оси Y
        std::string yAxisLabel = yName + " (" + yUnit + ")";

        drawList->AddText(ImVec2(plotMin.x, pos.y + 5.0f), textColor, yAxisLabel.c_str());

        // подпись оси X
        std::string xAxisLabel = xName + " (" + xUnit + ")";

        ImVec2 xLabelSize = ImGui::CalcTextSize(xAxisLabel.c_str());

        drawList->AddText(ImVec2(plotMin.x + (plotWidth - xLabelSize.x) / 2.0f, plotMax.y + 23.0f), textColor, xAxisLabel.c_str());

        // линния графика
        for (std::size_t i = 1; i < xValues.size(); i++)
        {
            float x1 = plotMin.x + static_cast<float>((xValues[i - 1] - minX) / xRange) * plotWidth;

            float x2 = plotMin.x + static_cast<float>((xValues[i] - minX) / xRange) * plotWidth;

            float y1 = plotMax.y - static_cast<float>((yValues[i - 1] - minY) / yRange) * plotHeight;

            float y2 = plotMax.y - static_cast<float>((yValues[i] - minY) / yRange) * plotHeight;

            drawList->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), IM_COL32(40, 180, 230, 255), 2.0f);
        }

        ImGui::Dummy(size);

        ImGui::Text("%s: %.4f", translate("minimum_y").c_str(), minY);
        ImGui::Text("%s: %.4f", translate("maximum_y").c_str(), maxY);

        ImGui::Text("%s: %d", translate("points").c_str(), static_cast<int>(yValues.size()));
    }

};



class VisualGraphSaveNode : public ImFlow::BaseNode
{
public:
    VisualGraphSaveNode()
    {
        setTitle(translate("graph_save_node"));
        setStyle(createNodeStyle(IM_COL32(120, 100, 220, 255)));

        addIN<Signal>("X", Signal{}, SameTypeNoCycles()
        );

        addIN<Signal>("Y", Signal{}, SameTypeNoCycles()
        );
    }

    void draw() override
    {
        setTitle(translate("graph_save_node"));
        Signal signalX = getInVal<Signal>("X");
        Signal signalY = getInVal<Signal>("Y");

        const auto& sourceX = signalX.values;
        const auto& sourceY = signalY.values;

        if (sourceX.empty() || sourceY.empty() ||sourceX.size() != sourceY.size())
        {
            ImGui::Text("%s", translate("waiting_signals").c_str());
            return;
        }

        // убираем кривые значения
        std::vector<double> xValues;
        std::vector<double> yValues;

        for (std::size_t i = 0; i < sourceX.size(); ++i)
        {
            if (std::isfinite(sourceX[i]) && std::isfinite(sourceY[i]))
            {
                xValues.push_back(sourceX[i]);
                yValues.push_back(sourceY[i]);
            }
        }

        if (xValues.size() < 2)
        {
            ImGui::Text("%s", translate("waiting_signals").c_str());
            return;
        }

        ImGui::Text("%s: %s (%s)", translate("axis_x").c_str(), signalX.name.c_str(), signalX.unit.c_str());

        ImGui::Text("%s: %s (%s)", translate("axis_y").c_str(), signalY.name.c_str(), signalY.unit.c_str());

        ImGui::Text("%s: %d", translate("points").c_str(), static_cast<int>(xValues.size()));

        ImGui::Separator();

        // диапазоны данных
        double minX = *std::min_element(xValues.begin(), xValues.end());

        double maxX = *std::max_element(xValues.begin(), xValues.end());

        double minY = *std::min_element(yValues.begin(), yValues.end());

        double maxY = *std::max_element(yValues.begin(), yValues.end());

        // защита от нулевого диапазона
        if (minX == maxX)
        {
            minX -= 1.0;
            maxX += 1.0;
        }

        if (minY == maxY)
        {
            minY -= 1.0;
            maxY += 1.0;
        }

        // отображение графика внутри узла
        const float graphWidth = 380.0f;
        const float graphHeight = 260.0f;

        ImVec2 graphPos = ImGui::GetCursorScreenPos();

        ImGui::Dummy(ImVec2(graphWidth, graphHeight));

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        ImVec2 graphEnd(graphPos.x + graphWidth, graphPos.y + graphHeight);

        // белый фон области графика
        drawList->AddRectFilled(graphPos, graphEnd, IM_COL32(255, 255, 255, 255));

        // область построения линии
        const float left = 45.0f;
        const float right = 12.0f;
        const float top = 12.0f;
        const float bottom = 32.0f;

        float plotWidth = graphWidth - left - right;
        float plotHeight = graphHeight - top - bottom;

       
// сетка и числовые подписи осей
        for (int i = 0; i <= 5; ++i)
        {
            float x = graphPos.x + left +  plotWidth * i / 5.0f;

            float y = graphPos.y + top + plotHeight * i / 5.0f;

            // вертикальная линия сетки
            drawList->AddLine(
                ImVec2(x, graphPos.y + top), ImVec2(x, graphPos.y + top + plotHeight), IM_COL32(210, 210, 210, 255)
            );

            // горизонтальная линия сетки
            drawList->AddLine(ImVec2(graphPos.x + left, y), ImVec2(graphPos.x + left + plotWidth, y), IM_COL32(210, 210, 210, 255)
            );

            // значение X
            double xValue = minX +(maxX - minX) * i / 5.0;

            char xLabel[32];
            snprintf(xLabel, sizeof(xLabel), "%.3g", xValue);

            ImVec2 xTextSize = ImGui::CalcTextSize(xLabel);

            drawList->AddText(ImVec2(x - xTextSize.x / 2, graphPos.y + top + plotHeight + 5), IM_COL32(30, 30, 30, 255), xLabel);

            // значение Y
            double yValue = maxY - (maxY - minY) * i / 5.0;

            char yLabel[32];
            snprintf(yLabel, sizeof(yLabel), "%.3g", yValue);

            ImVec2 yTextSize = ImGui::CalcTextSize(yLabel);

            drawList->AddText(ImVec2(graphPos.x + left - yTextSize.x - 7,  y - yTextSize.y / 2), IM_COL32(30, 30, 30, 255), yLabel);
        }


        // оси
        drawList->AddLine(ImVec2(graphPos.x + left, graphPos.y + top), ImVec2(graphPos.x + left, graphPos.y + top + plotHeight), IM_COL32(40, 40, 40, 255), 2.0f);

        drawList->AddLine(ImVec2(graphPos.x + left, graphPos.y + top + plotHeight), ImVec2(graphPos.x + left + plotWidth, graphPos.y + top + plotHeight), IM_COL32(40, 40, 40, 255), 2.0f);

        // построение линии по входным данным
        for (std::size_t i = 1; i < xValues.size(); ++i)
        {
            float x1 = graphPos.x + left + static_cast<float>((xValues[i - 1] - minX) / (maxX - minX) * plotWidth);

            float y1 = graphPos.y + top + plotHeight - static_cast<float>((yValues[i - 1] - minY) / (maxY - minY) * plotHeight);

            float x2 = graphPos.x + left + static_cast<float>((xValues[i] - minX) / (maxX - minX) * plotWidth);

            float y2 = graphPos.y + top + plotHeight - static_cast<float>( (yValues[i] - minY) / (maxY - minY) * plotHeight);

            drawList->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), IM_COL32(30, 100, 220, 255), 2.0f);
        }

        // подписи осей с единицами измерения
        std::string xAxisLabel = signalX.name;

        if (!signalX.unit.empty())
            xAxisLabel += " (" + signalX.unit + ")";

        std::string yAxisLabel = signalY.name;

        if (!signalY.unit.empty())
            yAxisLabel += " (" + signalY.unit + ")";

        // подпись Y
        drawList->AddText(ImVec2(graphPos.x + left, graphPos.y + 2), IM_COL32(30, 30, 30, 255), yAxisLabel.c_str());

        // подпись X
        ImVec2 xLabelSize = ImGui::CalcTextSize(xAxisLabel.c_str());

        drawList->AddText(ImVec2(graphPos.x + left + plotWidth / 2 - xLabelSize.x / 2, graphPos.y + graphHeight - 17), IM_COL32(30, 30, 30, 255), xAxisLabel.c_str());

        ImGui::Separator();

        // сохранение графика
        if (ImGui::Button(translate("save_graph").c_str()))
        {
            const char* filters[] = { "*.png" };

            const char* filePath = tinyfd_saveFileDialog(translate("save_graph").c_str(), "graph.png", 1, filters, "PNG files" );

            if (filePath == nullptr)
                return;

            mglGraph gr;

            // белый фон
            gr.Clf(mglColor(1, 1, 1));

            mglData x(static_cast<long>(xValues.size()));
            mglData y(static_cast<long>(yValues.size()));

            for (std::size_t i = 0; i < xValues.size(); ++i)
            {
                x.a[i] = xValues[i];
                y.a[i] = yValues[i];
            }

            gr.SetRanges(minX, maxX, minY, maxY);

            gr.SetFontSize(3);
            gr.Axis();
            gr.Grid();
            gr.Plot(x, y, "b");

            std::string xLabel = signalX.name + " (" + signalX.unit + ")";

            std::string yLabel = signalY.name + " (" + signalY.unit + ")";

            gr.Label('x', xLabel.c_str());
            gr.Label('y', yLabel.c_str());

            gr.WritePNG(filePath);

            tinyfd_messageBox(translate("save_graph").c_str(), translate("graph_saved").c_str(), "ok", "info", 1);
        }
    }
};


class VisualExecutionTimeNode : public ImFlow::BaseNode
{
public:
    VisualExecutionTimeNode()
    {
        setTitle(translate("execution_time_node"));
        setStyle(createNodeStyle(IM_COL32(37, 99, 235, 255)));

        addIN<Signal>("In", Signal{}, SameTypeNoCycles());
    }

    void draw() override
    {
        setTitle(translate("execution_time_node"));
        Signal signal = getInVal<Signal>("In");

        ImGui::Text("%s: %s", translate("signal").c_str(), signal.name.c_str());

        ImGui::Separator();


        ImGui::Text("%s: %.3f us", translate("execution_time_node").c_str(), signal.executionTimeMs * 1000.0);
    }
};