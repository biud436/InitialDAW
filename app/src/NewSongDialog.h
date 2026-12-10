/**
 * 새 곡 대화상자입니다.
 *
 * 템플릿 목록, 선택한 템플릿의 편성, 제목을 표시합니다.
 * 생성 버튼을 누르면 저장할 위치를 선택하고 템플릿으로 곡을 생성해 엽니다.
 */
#pragma once

#include "composition/Templates.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw
{

class NewSongDialog final : public juce::Component, private juce::ListBoxModel
{
public:
    NewSongDialog (std::vector<mr::SongTemplate> templates, juce::File directory, juce::String missingFolder = {});

    /**
     * 선택한 템플릿과 파일로 곡을 생성하는 함수
     *
     * 성공하면 true를 반환하고 대화상자를 닫습니다.
     * 실패하면 대화상자에 오류 문구를 표시합니다.
     */
    std::function<bool (const mr::SongTemplate&, const juce::String& title, const juce::File& file, juce::String& error)> onCreate;

    int selectedTemplate() const { return list_.getSelectedRow(); }
    void selectTemplate (int row) { list_.selectRow (row); }
    juce::String title() const { return title_.getText().trim(); }
    /**
     * 파일 선택을 건너뛰고 곡을 생성합니다.
     *
     * 테스트에서 사용합니다.
     */
    void create (const juce::File& file);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    int getNumRows() override { return (int) templates_.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int) override { repaint(); }
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { chooseFile(); }
    void chooseFile();
    juce::Rectangle<int> detailArea() const;

    std::vector<mr::SongTemplate> templates_;
    juce::File directory_;
    juce::String missingFolder_;
    juce::ListBox list_;
    juce::TextEditor title_;
    juce::Label error_;
    juce::TextButton create_, cancel_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

} // namespace daw
