#pragma once

#include "student_benchmark.hpp"

#include <future>
#include <optional>
#include <string>
#include <string_view>

struct ImFont;

class StudentApp {
public:
    void draw(ImFont& heading_font);

private:
    enum class SearchField { id, first_name, last_name, year, last_name_year, score };

    struct SearchQuery {
        SearchField field = SearchField::id;
        int id = 1;
        int year_from = 2000;
        int year_to = 2005;
        double score_from = 4.0;
        double score_to = 5.0;
        std::string first_name;
        std::string last_name;
        bool year_range = false;
        bool score_range = false;

        [[nodiscard]] std::string_view validation_error() const;
        [[nodiscard]] Set<RecordId> run(const students::StudentCatalog& catalog) const;
        [[nodiscard]] std::string description() const;
    };

    void draw_header(ImFont& heading_font);
    void draw_entry();
    void draw_manual_form();
    void draw_generator();
    void draw_tables();
    void draw_search();
    void draw_query_fields();
    void draw_comparison();
    void draw_student_table(bool search_results) const;
    void draw_export(bool search_results);

    void append_student();
    void start_generation();
    void start_backend_change(students::Backend backend);
    void finish_catalog_task();
    void start_comparison();
    void finish_comparison();
    [[nodiscard]] bool busy() const;
    void refresh_visible_search();
    void search();
    void refresh_search_results();
    void clear_search_results();
    void export_csv(bool search_results);
    void set_status(std::string message, bool error = false);

    students::StudentCatalog catalog_;
    ArraySequence<RecordId> matches_;
    students::Student draft_{1, "", "", 2000, 4.0};
    students::GenerationOptions generation_{1000, 42, 1998, 2007};
    int generation_count_ = 1000;

    SearchQuery query_;
    bool has_query_result_ = false;
    bool reset_table_scroll_ = false;

    std::string csv_path_;
    bool confirm_overwrite_ = false;
    std::string status_ = "Добавьте студента или сгенерируйте набор данных";
    bool status_error_ = false;
    std::optional<students::Backend> pending_backend_;
    std::optional<student_benchmark::QueryComparison> comparison_;
    std::string comparison_query_;
    std::string comparison_error_;

    // workers may read catalog_ until their futures are destroyed
    std::future<students::StudentCatalog> catalog_task_;
    std::future<student_benchmark::QueryComparison> comparison_task_;
};
