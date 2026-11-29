#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <filesystem>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <mutex>
#include <thread>
#include <future>
#include <cmath>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

// Структуры данных
struct Entry {
    size_t doc_id;
    size_t count;
    bool operator==(const Entry& other) const {
        return (doc_id == other.doc_id && count == other.count);
    }
};

struct RelativeIndex {
    size_t doc_id;
    float rank;
    bool operator==(const RelativeIndex& other) const {
        return (doc_id == other.doc_id && std::abs(rank - other.rank) < 0.0001f);
    }
};

struct RequestResponse {
    std::string requestId;
    bool found;
    std::vector<RelativeIndex> relevance;
};

//  Класс InvertedIndex
class InvertedIndex {
public:
    InvertedIndex() = default;

    void UpdateDocumentBase(const std::vector<std::string>& input_docs) {
        docs = input_docs;
        freq_dictionary.clear();
        std::mutex dict_mutex;
        std::vector<std::future<void>> futures;

        for (size_t i = 0; i < docs.size(); ++i) {
            futures.push_back(std::async(std::launch::async, [this, i, &dict_mutex]() {
                std::map<std::string, size_t> local_counts;
                std::stringstream ss(docs[i]);
                std::string word;
                while (ss >> word) {
                    std::string clean;
                    for (char c : word) {
                        if (std::isalpha(static_cast<unsigned char>(c)))
                            clean += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    }
                    if (!clean.empty()) local_counts[clean]++;
                }

                std::lock_guard<std::mutex> lock(dict_mutex);
                for (auto const& [w, count] : local_counts) {
                    freq_dictionary[w].push_back({ i, count });
                }
                }));
        }
        for (auto& f : futures) f.wait();
    }

    std::vector<Entry> GetWordCount(const std::string& word) const {
        std::string clean_word = cleanWord(word);
        if (freq_dictionary.count(clean_word)) {
            return freq_dictionary.at(clean_word);
        }
        return {};
    }

    // Вспомогательный метод для получения общей частоты слова во всем индексе (для сортировки запроса)
    size_t GetGlobalFrequency(const std::string& word) const {
        size_t total = 0;
        std::string clean = cleanWord(word);
        if (freq_dictionary.count(clean)) {
            for (const auto& entry : freq_dictionary.at(clean)) {
                total += entry.count;
            }
        }
        return total;
    }

    static std::string cleanWord(std::string w) {
        std::string clean;
        for (char c : w) {
            if (std::isalpha(static_cast<unsigned char>(c)))
                clean += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return clean;
    }

private:
    std::vector<std::string> docs;
    std::map<std::string, std::vector<Entry>> freq_dictionary;
};

// Класс SearchServer
class SearchServer {
public:
    SearchServer(InvertedIndex& idx) : _index(idx) {}

    std::vector<RequestResponse> search(const std::vector<std::string>& queries_input) {
        std::vector<RequestResponse> all_responses;

        for (size_t i = 0; i < queries_input.size(); ++i) {
            RequestResponse resp;
            // Формируем ID запроса (request001, request002...)
            std::stringstream ss;
            ss << "request" << std::setw(3) << std::setfill('0') << (i + 1);
            resp.requestId = ss.str();

            // Разбиение на уникальные слова
            std::stringstream qss(queries_input[i]);
            std::string w;
            std::set<std::string> unique_words;
            while (qss >> w) {
                std::string cleaned = InvertedIndex::cleanWord(w);
                if (!cleaned.empty()) unique_words.insert(cleaned);
            }

            if (unique_words.empty()) {
                resp.found = false;
                all_responses.push_back(resp);
                continue;
            }

            // Сортировка слов запроса по возрастанию глобальной частоты
            std::vector<std::string> sorted_query_words(unique_words.begin(), unique_words.end());
            std::sort(sorted_query_words.begin(), sorted_query_words.end(), [this](const std::string& a, const std::string& b) {
                return _index.GetGlobalFrequency(a) < _index.GetGlobalFrequency(b);
                });

            // Поиск пересечения документов
            std::set<size_t> candidates;
            bool first = true;
            bool possible = true;

            for (const auto& qw : sorted_query_words) {
                auto entries = _index.GetWordCount(qw);
                if (entries.empty()) {
                    possible = false;
                    break;
                }

                std::set<size_t> current_word_docs;
                for (const auto& e : entries) current_word_docs.insert(e.doc_id);

                if (first) {
                    candidates = current_word_docs;
                    first = false;
                }
                else {
                    std::set<size_t> intersect;
                    std::set_intersection(candidates.begin(), candidates.end(),
                        current_word_docs.begin(), current_word_docs.end(),
                        std::inserter(intersect, intersect.begin()));
                    candidates = intersect;
                }
                if (candidates.empty()) {
                    possible = false;
                    break;
                }
            }

            // Если документов нет
            if (!possible || candidates.empty()) {
                resp.found = false;
                all_responses.push_back(resp);
                continue;
            }

            // Расчет релевантности
            resp.found = true;
            std::map<size_t, double> abs_relevances;
            double max_abs = 0;

            for (size_t doc_id : candidates) {
                double sum_count = 0;
                for (const auto& qw : sorted_query_words) {
                    auto entries = _index.GetWordCount(qw);
                    for (const auto& e : entries) {
                        if (e.doc_id == doc_id) {
                            sum_count += e.count;
                            break;
                        }
                    }
                }
                abs_relevances[doc_id] = sum_count;
                if (sum_count > max_abs) max_abs = sum_count;
            }

            // Вычисление относительной релевантности и заполнение списка
            for (auto const& [doc_id, abs_val] : abs_relevances) {
                resp.relevance.push_back({ doc_id, static_cast<float>(abs_val / max_abs) });
            }

            // Сортировка по убыванию релевантности
            std::sort(resp.relevance.begin(), resp.relevance.end(), [](const RelativeIndex& a, const RelativeIndex& b) {
                return a.rank > b.rank;
                });

            all_responses.push_back(resp);
        }
        return all_responses;
    }

private:
    InvertedIndex& _index;
};

// ConverterJSON
class ConverterJSON {
    json configData;
    std::string configName;
    int maxResponses = 5;
public:
    ConverterJSON() {
        std::ifstream configFile("config.json");
        if (!configFile.is_open()) throw std::runtime_error("config.json missing");
        configFile >> configData;
        configName = configData["config"]["name"];
        if (configData["config"].contains("max_responses")) maxResponses = configData["config"]["max_responses"];
    }
    std::string getEngineName() const { return configName; }
    std::vector<std::string> GetTextDocuments() {
        std::vector<std::string> contents;
        for (const auto& path : configData["files"]) {
            std::ifstream file(path.get<std::string>());
            if (!file.is_open()) { contents.push_back(""); continue; }
            contents.push_back(std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>()));
        }
        return contents;
    }
    int GetResponsesLimit() { return maxResponses; }
    std::vector<std::string> GetRequests() {
        std::ifstream reqFile("requests.json");
        if (!reqFile.is_open()) return {};
        json reqData; reqFile >> reqData;
        std::vector<std::string> queries;
        if (reqData.contains("requests")) {
            for (const auto& q : reqData["requests"]) queries.push_back(q.get<std::string>());
        }
        return queries;
    }
    void putAnswers(const json& answersJson) {
        std::ofstream outFile("answers.json");
        json root; root["answers"] = answersJson;
        outFile << root.dump(4);
    }
};

// main
#ifndef UNIT_TESTING
int main() {
    json answersJson;

    try {
        ConverterJSON converter;
        std::vector<std::string> docs = converter.GetTextDocuments();

        InvertedIndex index;
        index.UpdateDocumentBase(docs);

        SearchServer server(index);
        std::vector<std::string> queries = converter.GetRequests();
        std::vector<RequestResponse> results = server.search(queries);

        answersJson = json::object();
        for (const auto& res : results) {
            json entry;
            entry["result"] = res.found ? "true" : "false";
            if (res.found) {
                json relArray = json::array();
                for (const auto& r : res.relevance) {
                    relArray.push_back({ {"docid", r.doc_id}, {"rank", r.rank} });
                }
                entry["relevance"] = relArray;
            }
            answersJson[res.requestId] = entry;
        }

        converter.putAnswers(answersJson);
        std::cout << "Success! Check answers.json" << std::endl;
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
      
    std::cout << "\nPress Enter to exit..." << std::endl;
    std::cin.get();

    return 0;
}
#endif