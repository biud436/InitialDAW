/**
 * 악보 PDF 파일을 운영체제의 인쇄 창으로 보냅니다.
 *
 * macOS에서는 PDFKit을 사용합니다.
 * 실패하면 error에 이유를 적습니다.
 */
#pragma once

#include <juce_core/juce_core.h>

namespace daw
{

#if JUCE_MAC
bool printPdfFile (const juce::File& pdf, juce::String& error);
#else
inline bool printPdfFile (const juce::File&, juce::String& error)
{
    error = juce::String::fromUTF8 ("이 운영체제에서는 악보 인쇄를 지원하지 않습니다. 악보 PDF 내보내기로 저장한 파일을 인쇄하십시오.");
    return false;
}
#endif

} // namespace daw
