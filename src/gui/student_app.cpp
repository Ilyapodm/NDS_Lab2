#include "student_app.hpp"
#include "palette.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <locale>
#include <stdexcept>
#include <utility>

namespace {

using students::Backend;

constexpr float sidebar_width = 308.0f;
constexpr const char* query_labels[] = {"ID", "Имя", "Фамилия", "Год рождения", "Фамилия и год", "Средний балл"};
constexpr const char* comparison_title = "Сравнение словарей";
constexpr ImGuiChildFlags card = ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding;

const char* backend_label(Backend backend) {
    return backend == Backend::avl ? "AVL-дерево" : "Отсортированный массив";
}

void section(const char* title) {
    ImGui::PushFont(nullptr, 19.0f);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
}

void hint(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, palette::muted);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

bool action(const char* label, bool primary = true, float width = -FLT_MIN) {
    if (primary) {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::background);
        ImGui::PushStyleColor(ImGuiCol_Button, palette::accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, palette::accent_hover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, palette::accent_hover);
    }
    const bool pressed = ImGui::Button(label, {width, 36.0f});
    if (primary) {
        ImGui::PopStyleColor(4);
    }
    return pressed;
}

void field_label(const char* label) {
    ImGui::TextColored(palette::muted, "%s", label);
    ImGui::SetNextItemWidth(-FLT_MIN);
}

bool number_field(const char* label, int& value) {
    ImGui::PushID(label);
    field_label(label);
    const bool changed = ImGui::InputInt("##integer", &value, 0);
    ImGui::PopID();
    return changed;
}

bool score_field(const char* label, double& value) {
    ImGui::PushID(label);
    field_label(label);
    const bool changed = ImGui::InputDouble("##score", &value, 0.0, 0.0, "%.2f");
    ImGui::PopID();
    return changed;
}

bool text_field(const char* label, const char* placeholder, std::string& value) {
    ImGui::PushID(label);
    field_label(label);
    const bool changed = ImGui::InputTextWithHint("##text", placeholder, &value);
    ImGui::PopID();
    return changed;
}

void row_heading(const char* title, std::size_t count) {
    section(title);
    ImGui::SameLine();
    ImGui::TextColored(palette::accent, "%zu", count);
}

void empty_state(const char* title, const char* subtitle) {
    ImGui::Spacing();
    ImGui::Spacing();
    section(title);
    hint(subtitle);
}

bool blank(const std::string& value) {
    return value.find_first_not_of(" \t\r\n\v\f") == std::string::npos;
}

bool valid_year(int year) {
    return year >= 1 && year <= 9999;
}

bool valid_score(double score) {
    return std::isfinite(score) && score >= 0.0 && score <= 5.0;
}

double rounded_score(double score) {
    return std::round(score * 100.0) / 100.0;
}

std::filesystem::path utf8_path(const std::string& value) {
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

void write_csv_text(std::ostream& output, const std::string& value) {
    output.put('"');
    for (const char character : value) {
        if (character == '"') {
            output.put('"');
        }
        output.put(character);
    }
    output.put('"');
}

} // namespace

std::string_view StudentApp::SearchQuery::validation_error() const {
    if ((field == SearchField::first_name && blank(first_name))
        || ((field == SearchField::last_name || field == SearchField::last_name_year) && blank(last_name))) {
        return "Введите имя или фамилию, по которым хотите искать";
    }
    if ((field == SearchField::year || field == SearchField::last_name_year)
        && (!valid_year(year_from) || (year_range && (!valid_year(year_to) || year_to < year_from)))) {
        return "Проверьте год рождения и порядок границ диапазона";
    }
    if (field == SearchField::score
        && (!valid_score(score_from) || (score_range && (!valid_score(score_to) || score_to < score_from)))) {
        return "Укажите баллы от 0 до 5 в порядке возрастания";
    }
    return {};
}

Set<RecordId> StudentApp::SearchQuery::run(const students::StudentCatalog& catalog) const {
    switch (field) {
        case SearchField::id: return catalog.find_by_id(id);
        case SearchField::first_name: return catalog.find_by_first_name(first_name);
        case SearchField::last_name: return catalog.find_by_last_name(last_name);
        case SearchField::year:
            return year_range ? catalog.find_year_range(year_from, year_to)
                              : catalog.find_by_year(year_from);
        case SearchField::last_name_year:
            return year_range ? catalog.find_last_name_year_range(last_name, year_from, year_to)
                              : catalog.find_by_last_name_and_year(last_name, year_from);
        case SearchField::score:
            return score_range ? catalog.find_score_range(rounded_score(score_from), rounded_score(score_to))
                               : catalog.find_by_score(rounded_score(score_from));
    }
    throw std::logic_error("unknown query");
}

std::string StudentApp::SearchQuery::description() const {
    switch (field) {
        case SearchField::id: return std::format("ID {}", id);
        case SearchField::first_name: return std::format("Имя «{}»", first_name);
        case SearchField::last_name: return std::format("Фамилия «{}»", last_name);
        case SearchField::year:
        case SearchField::last_name_year: {
            const auto years = year_range ? std::format("{}–{}", year_from, year_to) : std::to_string(year_from);
            return field == SearchField::year ? std::format("Год рождения {}", years)
                                              : std::format("Фамилия «{}», год рождения {}", last_name, years);
        }
        case SearchField::score:
            return score_range ? std::format("Средний балл {:.2f}–{:.2f}", rounded_score(score_from), rounded_score(score_to))
                               : std::format("Средний балл {:.2f}", rounded_score(score_from));
    }
    throw std::logic_error("unknown query");
}

void StudentApp::draw(ImFont& heading_font) {
    finish_catalog_task();
    finish_comparison();
    const auto& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.WorkPos);
    ImGui::SetNextWindowSize(viewport.WorkSize);
    constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
                         | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar;
    ImGui::Begin("##student_app", nullptr, flags);
    draw_header(heading_font);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {17.0f, 15.0f});

    draw_entry();
    ImGui::SameLine();
    draw_tables();

    ImGui::PopStyleVar();
    ImGui::Separator();
    ImGui::TextColored(status_error_ ? palette::error : palette::muted, "%s", status_.c_str());
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::SetTooltip("%s", status_.c_str());
    }
    ImGui::End();
}

void StudentApp::draw_header(ImFont& heading_font) {
    ImGui::PushFont(&heading_font, 30.0f);
    ImGui::TextUnformatted("Студенты");
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::TextColored(palette::accent, "%zu", catalog_.size());

    constexpr const char* index_state = "6 индексов";
    const float state_width = ImGui::CalcTextSize(index_state).x;
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - state_width);
    ImGui::TextColored(palette::accent, "%s", index_state);
    hint("ЛР 2  /  Индексация данных");
    ImGui::BeginDisabled(busy());
    if (action(backend_label(Backend::avl), catalog_.backend() == Backend::avl, 150.0f)) {
        start_backend_change(Backend::avl);
    }
    ImGui::SameLine();
    if (action(backend_label(Backend::sorted_array), catalog_.backend() == Backend::sorted_array, 245.0f)) {
        start_backend_change(Backend::sorted_array);
    }
    ImGui::EndDisabled();
    ImGui::Spacing();
}

void StudentApp::draw_entry() {
    const float footer = ImGui::GetTextLineHeightWithSpacing() * 1.6f;
    if (ImGui::BeginChild("data_controls", {sidebar_width, -footer}, card)) {
        section("Добавление студентов");
        ImGui::BeginDisabled(busy());
        if (ImGui::BeginTabBar("student_entry")) {
            if (ImGui::BeginTabItem("Вручную")) {
                draw_manual_form();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Генератор")) {
                draw_generator();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndDisabled();

        ImGui::Spacing();
        ImGui::Separator();
        hint("Новые записи сразу появятся в поиске");
    }
    ImGui::EndChild();
}

void StudentApp::draw_tables() {
    const float footer = ImGui::GetTextLineHeightWithSpacing() * 1.6f;
    if (ImGui::BeginChild("catalog", {0.0f, -footer}, card)) {
        if (ImGui::BeginTabBar("catalog_view")) {
            if (ImGui::BeginTabItem("Исходные данные")) {
                row_heading("Студентов в каталоге", catalog_.size());
                draw_export(false);
                if (catalog_.size() == 0) {
                    empty_state("Список пуст", "Добавьте студента вручную или откройте генератор");
                } else {
                    draw_student_table(false);
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Поиск")) {
                draw_search();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::EndChild();
}

void StudentApp::draw_manual_form() {
    ImGui::Spacing();
    number_field("ID", draft_.id);
    text_field("Имя", "Анна", draft_.first_name);
    text_field("Фамилия", "Иванова", draft_.last_name);
    number_field("Год рождения", draft_.birth_year);
    score_field("Средний балл (0–5)", draft_.average_score);
    if (action("Добавить студента")) {
        append_student();
    }
}

void StudentApp::draw_generator() {
    ImGui::Spacing();
    number_field("Количество", generation_count_);
    field_label("Seed");
    ImGui::InputScalar("##generation_seed", ImGuiDataType_U32, &generation_.seed);
    number_field("Год рождения от", generation_.first_year);
    number_field("Год рождения до", generation_.last_year);
    if (action(catalog_.size() == 0 ? "Сгенерировать" : "Заменить набор")) {
        if (catalog_.size() == 0) {
            start_generation();
        } else {
            ImGui::OpenPopup("Заменить исходные данные?");
        }
    }
    if (ImGui::BeginPopupModal("Заменить исходные данные?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Текущий список студентов будет заменён сгенерированным.");
        if (action("Заменить", true, 130.0f)) {
            start_generation();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (action("Отмена", false, 110.0f)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void StudentApp::draw_search() {
    if (ImGui::BeginTable("query_form", 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("query", ImGuiTableColumnFlags_WidthFixed, 220.0f);
        ImGui::TableSetupColumn("values", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();

        field_label("Поле");
        int query_index = static_cast<int>(query_.field);
        if (ImGui::Combo("##query_type", &query_index, query_labels, std::size(query_labels))) {
            query_.field = static_cast<SearchField>(query_index);
            clear_search_results();
        }
        ImGui::BeginDisabled(comparison_task_.valid());
        const bool search_requested = action("Найти");
        ImGui::EndDisabled();
        ImGui::BeginDisabled(busy() || catalog_.size() == 0);
        const bool comparison_requested = action("Сравнить словари", false);
        ImGui::EndDisabled();

        ImGui::TableNextColumn();
        draw_query_fields();
        ImGui::EndTable();
        if (search_requested) {
            search();
        } else if (comparison_requested) {
            start_comparison();
        }
    }

    ImGui::Separator();
    row_heading("Найдено записей", matches_.size());
    draw_export(true);
    if (!has_query_result_) {
        empty_state("Поиск по каталогу", "Выберите поле, задайте значение и нажмите «Найти»");
    } else if (matches_.empty()) {
        empty_state("Совпадений нет", "Проверьте значение или измените условия поиска");
    } else {
        draw_student_table(true);
        reset_table_scroll_ = false;
    }
    draw_comparison();
}

void StudentApp::draw_query_fields() {
    bool edited = false;
    switch (query_.field) {
        case SearchField::id: edited = number_field("ID", query_.id); break;
        case SearchField::first_name: edited = text_field("Имя", "Анна", query_.first_name); break;
        case SearchField::last_name: edited = text_field("Фамилия", "Иванов", query_.last_name); break;
        case SearchField::year:
        case SearchField::last_name_year:
            if (query_.field == SearchField::last_name_year) {
                edited |= text_field("Фамилия", "Иванов", query_.last_name);
            }
            edited |= ImGui::Checkbox("Диапазон лет", &query_.year_range);
            edited |= number_field(query_.year_range ? "С года" : "Год рождения", query_.year_from);
            if (query_.year_range) {
                edited |= number_field("По год", query_.year_to);
            }
            break;
        case SearchField::score:
            edited |= ImGui::Checkbox("Диапазон баллов", &query_.score_range);
            edited |= score_field(query_.score_range ? "От (0–5)" : "Средний балл (0–5)", query_.score_from);
            if (query_.score_range) {
                edited |= score_field("До (0–5)", query_.score_to);
            }
            break;
    }
    if (query_.field == SearchField::first_name || query_.field == SearchField::last_name || query_.field == SearchField::last_name_year) {
        hint("Точное совпадение с учётом регистра");
    }
    if (edited) {
        clear_search_results();
    }
}

void StudentApp::draw_comparison() {
    if (!ImGui::IsPopupOpen(comparison_title)) {
        return;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
    if (!ImGui::BeginPopupModal(comparison_title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        return;
    }
    ImGui::Dummy({500.0f, 0.0f});
    ImGui::TextWrapped("%s", comparison_query_.c_str());
    ImGui::TextColored(palette::muted, "Студентов: %zu", catalog_.size());
    ImGui::Separator();

    if (comparison_) {
        if (ImGui::BeginTable("comparison_times", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Операция");
            ImGui::TableSetupColumn(backend_label(Backend::avl));
            ImGui::TableSetupColumn(backend_label(Backend::sorted_array));
            ImGui::TableHeadersRow();

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("Построение");
            ImGui::TableNextColumn();
            ImGui::Text("%.3f мс", comparison_->avl.build_ms);
            ImGui::TableNextColumn();
            ImGui::Text("%.3f мс", comparison_->sorted_array.build_ms);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("Поиск");
            ImGui::TableNextColumn();
            ImGui::Text("%.3f мкс", comparison_->avl.search_us);
            ImGui::TableNextColumn();
            ImGui::Text("%.3f мкс", comparison_->sorted_array.search_us);
            ImGui::EndTable();
        }
        ImGui::TextColored(palette::accent, "Ответы совпали. Найдено записей: %zu", comparison_->matches);
        hint("Построение включает копирование записей и создание шести индексов");
        ImGui::TextColored(palette::muted, "Поиск с формированием ответа · медиана %zu запусков",
                           student_benchmark::QueryComparison::search_repetitions);
    } else if (!comparison_error_.empty()) {
        ImGui::TextColored(palette::error, "%s", comparison_error_.c_str());
    } else {
        hint("Выполняется построение и поиск на обоих словарях…");
    }

    ImGui::BeginDisabled(comparison_task_.valid());
    if (action("Закрыть", false, 130.0f)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::EndPopup();
}

void StudentApp::draw_student_table(bool search_results) const {
    constexpr auto flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH
                         | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY;
    if (search_results && reset_table_scroll_) {
        ImGui::SetNextWindowScroll({-1.0f, 0.0f});
    }
    if (!ImGui::BeginTable("students_table", 5, flags, {0.0f, -FLT_MIN})) {
        return;
    }
    ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 58.0f);
    ImGui::TableSetupColumn("Имя", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Фамилия", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Год");
    ImGui::TableSetupColumn("Балл");
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();

    const auto count = search_results ? matches_.size() : catalog_.size();
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(count));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto position = static_cast<RecordId>(row);
            const auto& student = catalog_.at(search_results ? matches_[position] : position);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(palette::accent, "%d", student.id);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(student.first_name.c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(student.last_name.c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("%d", student.birth_year);
            ImGui::TableSetColumnIndex(4);
            ImGui::Text("%.2f", student.average_score);
        }
    }
    ImGui::EndTable();
}

void StudentApp::append_student() {
    if (busy()) {
        return;
    }
    if (draft_.id <= 0 || catalog_.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        set_status("Укажите положительный ID или проверьте размер набора", true);
        return;
    }
    if (blank(draft_.first_name) || blank(draft_.last_name)) {
        set_status("Введите имя и фамилию", true);
        return;
    }
    if (!valid_year(draft_.birth_year) || !valid_score(draft_.average_score)) {
        set_status("Год должен быть от 1 до 9999, средний балл от 0 до 5", true);
        return;
    }
    if (catalog_.contains_id(draft_.id)) {
        set_status("Студент с таким ID уже есть", true);
        return;
    }

    try {
        draft_.average_score = rounded_score(draft_.average_score);
        catalog_.append(draft_);
        const auto added_id = draft_.id;
        draft_.first_name.clear();
        draft_.last_name.clear();
        while (draft_.id < std::numeric_limits<int>::max() && catalog_.contains_id(draft_.id)) {
            ++draft_.id;
        }

        set_status("Добавлен студент с ID " + std::to_string(added_id));
        refresh_visible_search();
    } catch (const std::exception& error) {
        set_status(std::string("Не удалось добавить студента: ") + error.what(), true);
    }
}

void StudentApp::start_generation() {
    if (busy()) {
        return;
    }
    if (generation_count_ <= 0 || !valid_year(generation_.first_year) || !valid_year(generation_.last_year)
        || generation_.first_year > generation_.last_year) {
        set_status("Проверьте количество студентов и границы диапазона лет", true);
        return;
    }
    auto options = generation_;
    options.count = static_cast<std::size_t>(generation_count_);
    try {
        catalog_task_ = std::async(std::launch::async, [options, backend = catalog_.backend()] {
            return students::generate_student_catalog(options, backend);
        });
        set_status("Генерация студентов…");
    } catch (const std::exception& error) {
        set_status(std::string("Не удалось запустить генерацию: ") + error.what(), true);
    }
}

void StudentApp::start_backend_change(Backend backend) {
    if (busy() || backend == catalog_.backend()) {
        return;
    }
    try {
        catalog_task_ = std::async(std::launch::async, [this, backend] {
            return catalog_.reindexed(backend);
        });
        pending_backend_ = backend;
        set_status(std::string("Построение индексов: ") + backend_label(backend));
    } catch (const std::exception& error) {
        set_status(std::string("Не удалось запустить построение: ") + error.what(), true);
    }
}

void StudentApp::finish_catalog_task() {
    if (!catalog_task_.valid()
        || catalog_task_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }

    const auto backend = std::exchange(pending_backend_, std::nullopt);
    try {
        catalog_ = catalog_task_.get();
    } catch (const std::exception& error) {
        set_status(std::string(backend ? "Ошибка построения индексов: " : "Ошибка генерации: ") + error.what(), true);
        return;
    }

    if (backend) {
        set_status(std::string("Индексы готовы · ") + backend_label(*backend));
        refresh_visible_search();
    } else {
        clear_search_results();
        draft_.id = static_cast<int>(std::min(catalog_.size() + 1,
                                             static_cast<std::size_t>(std::numeric_limits<int>::max())));
        set_status("Сгенерировано студентов: " + std::to_string(catalog_.size()));
    }
}

bool StudentApp::busy() const {
    return catalog_task_.valid() || comparison_task_.valid();
}

void StudentApp::start_comparison() {
    if (busy() || catalog_.size() == 0) {
        return;
    }
    if (const auto error = query_.validation_error(); !error.empty()) {
        set_status(std::string(error), true);
        return;
    }

    try {
        comparison_query_ = query_.description();
        comparison_.reset();
        comparison_error_.clear();
        comparison_task_ = std::async(std::launch::async, [this, query = query_] {
            return student_benchmark::compare_query(catalog_, [&query](const students::StudentCatalog& catalog) {
                return query.run(catalog);
            });
        });
        ImGui::OpenPopup(comparison_title);
        set_status("Сравнение AVL и массива…");
    } catch (const std::exception& error) {
        set_status(std::string("Не удалось запустить сравнение: ") + error.what(), true);
    }
}

void StudentApp::finish_comparison() {
    if (!comparison_task_.valid()
        || comparison_task_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }
    try {
        comparison_ = comparison_task_.get();
        set_status("Сравнение завершено. Ответы обоих словарей совпали");
    } catch (const std::exception& error) {
        comparison_error_ = std::string("Ошибка сравнения: ") + error.what();
        set_status(comparison_error_, true);
    }
}

void StudentApp::refresh_visible_search() {
    if (!has_query_result_) {
        return;
    }
    try {
        refresh_search_results();
    } catch (const std::exception& error) {
        clear_search_results();
        set_status(std::string("Ошибка обновления поиска: ") + error.what(), true);
    }
}

void StudentApp::clear_search_results() {
    matches_.clear();
    has_query_result_ = false;
}

void StudentApp::search() {
    clear_search_results();
    if (const auto error = query_.validation_error(); !error.empty()) {
        set_status(std::string(error), true);
        return;
    }

    try {
        refresh_search_results();
        set_status("Поиск завершён. Совпадений: " + std::to_string(matches_.size()));
    } catch (const std::exception& error) {
        set_status(std::string("Ошибка поиска: ") + error.what(), true);
    }
}

void StudentApp::refresh_search_results() {
    const auto found = query_.run(catalog_);
    ArraySequence<RecordId> refreshed;
    refreshed.reserve(found.size());
    found.for_each([&refreshed](RecordId id) { refreshed.append(id); });
    matches_ = std::move(refreshed);
    has_query_result_ = true;
    reset_table_scroll_ = true;
}

void StudentApp::draw_export(bool search_results) {
    constexpr float button_width = 140.0f;
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - button_width);
    ImGui::BeginDisabled(search_results ? matches_.empty() : catalog_.size() == 0);
    if (action("Экспорт CSV", false, button_width)) {
        csv_path_ = search_results ? "student-results.csv" : "students.csv";
        confirm_overwrite_ = false;
        ImGui::OpenPopup("Сохранить CSV");
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopupModal("Сохранить CSV", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Dummy({340.0f, 0.0f});
        if (text_field("Путь к файлу", "students.csv", csv_path_)) {
            confirm_overwrite_ = false;
        }
        if (confirm_overwrite_) {
            hint("Файл уже существует");
        }
        if (action(confirm_overwrite_ ? "Перезаписать" : "Сохранить", true, button_width)) {
            export_csv(search_results);
        }
        ImGui::SameLine();
        if (action("Отмена", false, 100.0f)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void StudentApp::export_csv(bool search_results) {
    if (blank(csv_path_)) {
        set_status("Укажите путь к CSV", true);
        return;
    }
    try {
        const auto path = std::filesystem::absolute(utf8_path(csv_path_));
        if (!confirm_overwrite_ && std::filesystem::is_regular_file(path)) {
            confirm_overwrite_ = true;
            return;
        }
        std::ofstream output;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.open(path);
        output.imbue(std::locale::classic());
        output << "id,first_name,last_name,birth_year,average_score\n" << std::fixed << std::setprecision(2);
        const auto count = search_results ? matches_.size() : catalog_.size();
        for (RecordId index = 0; index < count; ++index) {
            const auto& student = catalog_.at(search_results ? matches_[index] : index);
            output << student.id << ',';
            write_csv_text(output, student.first_name);
            output << ',';
            write_csv_text(output, student.last_name);
            output << ',' << student.birth_year << ',' << student.average_score << '\n';
        }
        output.close();
        const auto utf8 = path.u8string();
        set_status("CSV сохранён: " + std::string(utf8.begin(), utf8.end()));
        ImGui::CloseCurrentPopup();
    } catch (const std::exception& error) {
        set_status(std::string("Ошибка экспорта: ") + error.what(), true);
    }
}

void StudentApp::set_status(std::string message, bool error) {
    status_ = std::move(message);
    status_error_ = error;
}
