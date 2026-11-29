#include <gtest/gtest.h>
#include "main.cpp" 

using namespace std;
// Тест 1
TEST(TestCaseSearchServer, TestSimple) {
    const vector<string> docs = {
        "milk milk milk milk water water water",
        "milk water water",
        "milk milk milk milk milk water water water water water",
        "americano cappuccino"
    };
    const vector<string> request = { "milk water", "sugar" };

    const vector<vector<RelativeIndex>> expected = {
        { {2, 1.0f}, {0, 0.7f}, {1, 0.3f} },
        { }
    };

    InvertedIndex idx;
    idx.UpdateDocumentBase(docs);
    SearchServer srv(idx);
    auto result = srv.search(request);

    ASSERT_EQ(result.size(), 2);
    // Проверка первого запроса
    ASSERT_EQ(result[0].relevance.size(), 3);
    EXPECT_EQ(result[0].relevance[0].doc_id, 2);
    EXPECT_NEAR(result[0].relevance[0].rank, 1.0f, 0.001);
    EXPECT_NEAR(result[0].relevance[1].rank, 0.7f, 0.001);

    // Проверка второго запроса
    EXPECT_FALSE(result[1].found);
}

// Тест 2 
TEST(TestCaseSearchServer, TestTop5) {
    const vector<string> docs = {
        "london is the capital of great britain", "paris is the capital of france",
        "berlin is the capital of germany", "rome is the capital of italy",
        "madrid is the capital of spain", "lisboa is the capital of portugal",
        "bern is the capital of switzerland", "moscow is the capital of russia",
        "kiev is the capital of ukraine", "minsk is the capital of belarus",
        "astana is the capital of kazakhstan", "beijing is the capital of china",
        "tokyo is the capital of japan", "bangkok is the capital of thailand",
        "welcome to moscow the capital of russia the third rome", "amsterdam is the capital of netherlands",
        "helsinki is the capital of finland", "oslo is the capital of norway",
        "stockholm is the capital of sweden","riga is the capital of latvia",
        "tallinn is the capital of estonia","warsaw is the capital of poland",
    };
    const vector<string> request = { "moscow is the capital of russia" };

    InvertedIndex idx;
    idx.UpdateDocumentBase(docs);
    SearchServer srv(idx);
    auto result = srv.search(request);

    ASSERT_EQ(result.size(), 1);
    ASSERT_TRUE(result[0].found);
    bool found_doc_14 = false;
    for (auto& r : result[0].relevance) if (r.doc_id == 14) found_doc_14 = true;
    EXPECT_TRUE(found_doc_14);
}
