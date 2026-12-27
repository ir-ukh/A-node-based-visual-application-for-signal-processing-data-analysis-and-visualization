#pragma once
#include "tinyfiledialogs.h"
#include "imgui.h"
#include "Language.h"
#include "Data.h"
#include "Nodes.h"
#include "VisualNodes.h"
#include "D:\engOOP\json-develop\single_include\nlohmann\json.hpp"
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <stdexcept>
#include <cmath>
#include <memory>
#include <algorithm>
#include <cctype>
#include <system_error>

namespace fs = std::filesystem;
using json = nlohmann::json;
class Interface
{
private:
    ImFlow::ImNodeFlow nodeEditor; // хранит узлы и соединения

    // структура одного загруженного файла
    struct LoadedFile
    {
        std::string path;
        DataFile dataFile;
        DataNode dataNode;
        bool dataNodeReady = false;
    };

    std::vector<LoadedFile> loadedFiles;

    int selectedFileIndex = -1;

    bool isDarkTheme = true;

    //  исходные и вычисленные столбцы
    std::vector<Column> collectExportColumns(
        const LoadedFile& selectedFile
    )
    {
        // сохраняем все исходные столбцы
        std::vector<Column> result = selectedFile.dataFile.getColumns();

        if (result.empty())
            return result;

        // все вычисленные результаты
        std::vector<Signal> calculatedSignals;

        // все сигналы, которые используются другими узлами как входные
        std::vector<Signal> consumedSignals;

        // перебираем узлы редактора
        for (const auto& nodePair : nodeEditor.getNodes())
        {
            Signal signal;
            bool hasResult = false;

            std::vector<Signal> inputs;

            if (auto node = std::dynamic_pointer_cast<VisualMultiplyNode>(nodePair.second))
            {
                hasResult = node->getExportSignal(signal);
                node->getInputSignals(inputs);
            }

            // Sum Node
            else if (auto node = std::dynamic_pointer_cast<VisualSumNode>(nodePair.second))
            {
                hasResult = node->getExportSignal(signal);
                node->getInputSignals(inputs);
            }
            else if (auto node = std::dynamic_pointer_cast<VisualDivideNode>(nodePair.second))
            {
                hasResult = node->getExportSignal(signal);
                node->getInputSignals(inputs);
            }
            else if (auto node = std::dynamic_pointer_cast<VisualSubtractNode>(nodePair.second))
            {
                hasResult = node->getExportSignal(signal);
                node->getInputSignals(inputs);
            }
            // Integral Node
            else if (auto node = std::dynamic_pointer_cast<VisualIntegralNode>( nodePair.second))
            {
                hasResult = node->getExportSignal(signal);
                node->getInputSignals(inputs);
            }

            // запоминаем входы узла
            for (const Signal& input : inputs)
            {
                if (!input.sourceFileId.empty())
                    consumedSignals.push_back(input);
            }

            // запоминаем результат
            if (hasResult && signal.sourceFileId == selectedFile.path &&
                signal.values.size() == signal.time.size())
            {
                calculatedSignals.push_back(signal);
            }
        }

        // сравнение сигналов
        auto sameSignal = [](const Signal& a, const Signal& b)
            {
                return
                    a.sourceFileId == b.sourceFileId &&a.name == b.name &&
                    a.unit == b.unit &&a.time == b.time && a.values == b.values;
            };

        // добавляем только конечные результаты
        for (const Signal& signal : calculatedSignals)
        {
            bool isIntermediate = false;

            for (const Signal& consumed : consumedSignals)
            {
                if (sameSignal(signal, consumed))
                {
                    isIntermediate = true;
                    break;
                }
            }

            if (isIntermediate)
                continue;

            Column column;

            column.name = signal.name;
            column.unit = signal.unit;
            column.operationHistory = signal.operationHistory;
            column.values = signal.values;

            result.push_back(column);
        }

        return result;
    }

public:

    void draw()
    {
        ImGui::Begin(translate("title").c_str());

        // выбор языка

        int languageIndex = (currentLanguage == Language::Russian) ? 0 : 1;

        const char* languages[] = { u8"Русский", "English" };

        ImGui::SetNextItemWidth(130);

        if (ImGui::Combo(translate("language").c_str(), &languageIndex, languages, IM_ARRAYSIZE(languages)))
        {
            currentLanguage = (languageIndex == 0) ? Language::Russian : Language::English;
        }

        ImGui::SameLine();

        // выбор темы

        int themeIndex = isDarkTheme ? 0 : 1;

        std::string darkLabel = translate("dark_theme");
        std::string lightLabel = translate("light_theme");

        const char* themes[] = { darkLabel.c_str(), lightLabel.c_str() };
        // строим интерфейсик панель загрузки, узлы, область итд
        ImGui::SetNextItemWidth(130);

        if (ImGui::Combo( translate("theme").c_str(), &themeIndex, themes, IM_ARRAYSIZE(themes)))
        {
            isDarkTheme = (themeIndex == 0);

            if (isDarkTheme)
            {
                ImGui::StyleColorsDark();

                nodeEditor.getStyle().colors.background = IM_COL32(33, 41, 45, 255);

                nodeEditor.getStyle().colors.grid =  IM_COL32(200, 200, 200, 40);

                nodeEditor.getStyle().colors.subGrid =IM_COL32(200, 200, 200, 10);
            }
            else
            {
                ImGui::StyleColorsLight();

                nodeEditor.getStyle().colors.background = IM_COL32(245, 247, 250, 255);

                nodeEditor.getStyle().colors.grid = IM_COL32(100, 110, 120, 55);

                nodeEditor.getStyle().colors.subGrid = IM_COL32(100, 110, 120, 25);
            }

            // обновляем цвет поля узлов
            nodeEditor.getGrid().config().color = nodeEditor.getStyle().colors.background;

            // обновляем фон узлов
            for (auto& nodePair : nodeEditor.getNodes())
            {
                auto style = nodePair.second->getStyle();

                if (style)
                {
                    style->bg = isDarkTheme ? IM_COL32(55, 64, 75, 255) : IM_COL32(245, 247, 250, 255);
                }
            }
        }

        ImGui::Separator();

        //рабочая область

        ImVec2 availableSize = ImGui::GetContentRegionAvail();

        float leftWidth = availableSize.x * 0.20f;

        // левая панель

        ImGui::BeginChild("FilePanel", ImVec2(leftWidth, 0), true);

        ImGui::Text("%s", translate("workspace").c_str());

        ImGui::Separator();

        // кнопка открытия папки с TXT-файлами

        std::string openFolderLabel = translate("open_folder");

        if (ImGui::Button(openFolderLabel.c_str(), ImVec2(-1, 0)))
        {
            const char* selectedFolder = tinyfd_selectFolderDialog(openFolderLabel.c_str(), nullptr);

            if (selectedFolder != nullptr)
            {
                fs::path folderPath = fs::u8path(selectedFolder);

                std::error_code ec;

                if (!fs::exists(folderPath, ec) || !fs::is_directory(folderPath, ec))
                {
                    tinyfd_messageBox("Error", "Selected path is not a valid folder.", "ok", "error", 1);
                }
                else
                {
                    int loadedCount = 0;
                    int skippedCount = 0;

                    fs::directory_iterator it(folderPath, ec);
                    fs::directory_iterator end;

                    while (!ec && it != end)
                    {
                        const fs::directory_entry& entry = *it;

                        std::error_code entryError;

                        if (entry.is_regular_file(entryError))
                        {
                            // получаем расширение файла
                            std::string extension = entry.path().extension().u8string();

                            // переводим расширение в нижний регистр
                            std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c)
                                {
                                    return static_cast<char>(std::tolower(c));
                                }
                            );

                            // загружаем только TXT
                            if (extension == ".txt")
                            {
                                fs::path fullPath =fs::absolute(entry.path(), entryError).lexically_normal();

                                if (!entryError)
                                {
                                    std::string newPath =  fullPath.u8string();

                                    // проверяем, загружен ли файл ранее
                                    bool alreadyLoaded = false;

                                    for (int i = 0; i < static_cast<int>(loadedFiles.size()); i++)
                                    {
                                        fs::path existingPath =fs::u8path(loadedFiles[i].path);

                                        std::error_code pathError;

                                        existingPath = fs::absolute(existingPath, pathError).lexically_normal();

                                        if (!pathError && existingPath == fullPath)
                                        {
                                            selectedFileIndex = i;
                                            alreadyLoaded = true;
                                            break;
                                        }
                                    }

                                    // если файл ещё не загружен
                                    if (!alreadyLoaded)
                                    {
                                        LoadedFile newFile;

                                        newFile.path = newPath;

                                        if (newFile.dataFile.load(newPath))
                                        {
                                            newFile.dataNodeReady = newFile.dataNode.load(newFile.dataFile, newFile.path);

                                            loadedFiles.push_back(std::move(newFile));

                                            selectedFileIndex = static_cast<int>(loadedFiles.size()) - 1;

                                            loadedCount++;
                                        }
                                        else
                                        {
                                            skippedCount++;
                                        }
                                    }
                                }
                                else
                                {
                                    skippedCount++;
                                }
                            }
                        }

                        it.increment(ec);
                    }

                    // сообщаем результат загрузки
                    std::string message;

                    if (currentLanguage == Language::Russian)
                    {
                        message = "Загружено файлов: " + std::to_string(loadedCount) + "\nПропущено файлов: " + std::to_string(skippedCount);
                    }
                    else
                    {
                        message = "Loaded files: " + std::to_string(loadedCount) + "\nSkipped files: " + std::to_string(skippedCount);
                    }

                    tinyfd_messageBox(openFolderLabel.c_str(), message.c_str(), "ok", "info", 1);
                }
            }
        }

        ImGui::Separator();

        // список загруженных файлов

        ImGui::Text("%s:", translate("files").c_str());

        if (loadedFiles.empty())
        {
            ImGui::Text("%s", translate("no_data").c_str());
        }

        for (int i = 0; i < static_cast<int>(loadedFiles.size()); i++)
        {
            ImGui::PushID(i);

            std::string fileName = fs::u8path(loadedFiles[i].path).filename().u8string();

            bool selected = (selectedFileIndex == i);

            if (ImGui::Selectable(fileName.c_str(), selected))
            {
                selectedFileIndex = i;
            }

            ImGui::PopID();
        }

        ImGui::Separator();
        ImGui::Separator();

        // удаление выбранного файла

        if (selectedFileIndex >= 0 && selectedFileIndex < static_cast<int>(loadedFiles.size()))
        {
            if (ImGui::Button(translate("delete_file").c_str()))
            {
                loadedFiles.erase(loadedFiles.begin() + selectedFileIndex);

                if (loadedFiles.empty())
                {
                    selectedFileIndex = -1;
                }
                else if (selectedFileIndex >= static_cast<int>(loadedFiles.size()))
                {
                    selectedFileIndex = static_cast<int>(loadedFiles.size()) - 1;
                }
            }
        }

        // информация о выбранном файле

        if (selectedFileIndex >= 0 && selectedFileIndex < static_cast<int>(loadedFiles.size()))
        {
            LoadedFile& selectedFile = loadedFiles[selectedFileIndex];

            std::string fileName = fs::path(selectedFile.path).filename().string();

            ImGui::Text("%s:", translate("selected_file").c_str());

            ImGui::TextWrapped("%s", fileName.c_str());

            ImGui::Separator();

            ImGui::Text("%s", translate("columns").c_str());

            const std::vector<Column>& columns = selectedFile.dataFile.getColumns();

            for (int i = 0; i < static_cast<int>(columns.size()); i++)
            {
                ImGui::PushID(i);

                const Column& column = columns[i];

                if (ImGui::CollapsingHeader(
                    column.name.c_str()))
                {
                    ImGui::Indent();

                    ImGui::Text("%s: %s", translate("unit").c_str(), column.unit.c_str());

                    ImGui::Text("%s: %.4f", translate("minimum").c_str(), column.getMin());

                    ImGui::Text("%s: %.4f", translate("maximum").c_str(), column.getMax());

                    ImGui::Unindent();
                }

                ImGui::PopID();
            }

            ImGui::Separator();

            if (selectedFile.dataNodeReady)
            {
                ImGui::Text("%s", translate("node_ready").c_str());

                ImGui::Text("%s: %d", translate("total_values").c_str(),
                    static_cast<int>(selectedFile.dataNode.getOutputsCount()));
            }
            else
            {
                ImGui::Text("%s", translate("node_not_ready").c_str());
            }

            ImGui::Separator();
        }

        ImGui::EndChild();

        ImGui::SameLine();

        // правая панель

        ImGui::BeginChild(
            "NodePanel",
            ImVec2(0, 0),
            true
        );

        ImGui::Text("%s", translate("nodes").c_str());

        ImGui::Separator();

        if (ImGui::Button(translate("import_node").c_str()))
        {
            importNode();
        }

        ImGui::Separator();

        // Data Node

        if (ImGui::Button(translate("data_node").c_str()))
        {
            if (selectedFileIndex >= 0 && selectedFileIndex < static_cast<int>(loadedFiles.size()) && loadedFiles[selectedFileIndex].dataNodeReady)
            {
                int count = nodeEditor.getNodesCount();

                nodeEditor.addNode<VisualDataNode>(
                    ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f),
                    loadedFiles[selectedFileIndex].dataNode.getTimeOutput(),
                    loadedFiles[selectedFileIndex].dataNode.getOutputs()
                );
            }
            else
            {
                ImGui::OpenPopup("DataNodeError");
            }
        }

        if (ImGui::BeginPopup("DataNodeError"))
        {
            ImGui::Text("%s", translate("data_node_error").c_str());

            ImGui::EndPopup();
        }

        // Multiply Node

        if (ImGui::Button(translate("multiply_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualMultiplyNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }

        ImGui::SameLine();

        // Divide Node

        if (ImGui::Button(translate("divide_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualDivideNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }

        ImGui::SameLine();
        // Sum Node

        if (ImGui::Button(
            translate("sum_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualSumNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f)
            );
        }

        ImGui::SameLine();

        // Subtract Node

        if (ImGui::Button(
            translate("subtract_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualSubtractNode>(
                ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }

        ImGui::SameLine();

        // Integral Node

        if (ImGui::Button(
            translate("integral_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualIntegralNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }
        ImGui::SameLine();

        // Average Node

        if (ImGui::Button(translate("average_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualAverageNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }

        // Graph Node

        if (ImGui::Button(translate("graph_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualGraphNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }
        ImGui::SameLine();

        // Graph Save Node

        if (ImGui::Button(
            translate("graph_save_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualGraphSaveNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }

        // Execution Time Node

        if (ImGui::Button(translate("execution_time_node").c_str()))
        {
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualExecutionTimeNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f));
        }

        // рабочее поле узлов

        ImGui::BeginChild("NodeEditorWorkspace", ImVec2(0, 0), true);

        nodeEditor.setSize(ImGui::GetContentRegionAvail());

        nodeEditor.update();
        ImGui::EndChild();
        ImGui::EndChild();
        ImGui::End();
    }

    void importNode()
    {
        // открываем выбор JSON
        const char* filters[] = { "*.json" };

        const char* filePath = tinyfd_openFileDialog(
            "Import node",
            "",
            1,
            filters,
            "JSON files",
            0
        );

        // если окно выбора закрыто
        if (filePath == nullptr)
            return;

        try
        {
            // открываем файл
            std::ifstream file(filePath);

            if (!file.is_open())
            {
                tinyfd_messageBox("Import error", "Cannot open file.", "ok", "error", 1);
                return;
            }

            // читаем JSON
            json data;
            file >> data;
            file.close();

            // проверяем версию формата
            if (!data.contains("format_version") || data["format_version"] != 1)
            {
                throw std::runtime_error("Unsupported JSON format version.");
            }

            // проверяем тип узла
            if (!data.contains("node") || !data["node"].is_object() || !data["node"].contains("type") || data["node"]["type"] != "MultiplyNode")
            {
                throw std::runtime_error("Unknown node type.");
            }

            // проверяем параметры
            if (!data["node"].contains("parameters") || !data["node"]["parameters"].is_object() || !data["node"]["parameters"].contains("factor") || !data["node"]["parameters"]["factor"].is_number())
            {
                throw std::runtime_error("Invalid node parameters.");
            }

            double factor = data["node"]["parameters"]["factor"];

            if (!std::isfinite(factor))
            {
                throw std::runtime_error("Invalid multiplication factor.");
            }

            // создаём узел с восстановленным коэффициентом
            int count = nodeEditor.getNodesCount();

            nodeEditor.addNode<VisualMultiplyNode>(ImVec2(40.0f + count * 30.0f, 40.0f + count * 30.0f), factor);

            tinyfd_messageBox("Import", "Node imported successfully!", "ok", "info", 1);
        }
        catch (const std::exception& e)
        {
            tinyfd_messageBox("Import error", e.what(), "ok", "error", 1);
        }
    }
};
