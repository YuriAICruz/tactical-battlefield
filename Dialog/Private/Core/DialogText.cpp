#include "Core/DialogText.h"

namespace
{
// Bytes of the first `characters` code points (continuation bytes look like 10xxxxxx).
size_t PrefixBytes(const std::string& text, int32 characters)
{
	size_t i = 0;
	for (int32 count = 0; i < text.size() && count < characters; ++count)
	{
		for (++i; i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80; ++i)
		{
		}
	}
	return i;
}

void WrapParagraph(const std::string& paragraph, int32 columns, std::vector<std::string>& out)
{
	if (columns <= 0 || DialogTextLength(paragraph) <= columns)
	{
		out.push_back(paragraph);
		return;
	}

	std::string line;
	for (size_t start = 0; start <= paragraph.size();)
	{
		size_t end = paragraph.find(' ', start);
		end = end == std::string::npos ? paragraph.size() : end;
		std::string word = paragraph.substr(start, end - start);
		start = end + 1;
		if (word.empty())
		{
			continue;
		}
		if (!line.empty() && DialogTextLength(line) + 1 + DialogTextLength(word) <= columns)
		{
			line += " " + word;
			continue;
		}
		if (!line.empty())
		{
			out.push_back(line);
		}
		while (DialogTextLength(word) > columns)
		{
			const size_t bytes = PrefixBytes(word, columns);
			out.push_back(word.substr(0, bytes));
			word.erase(0, bytes);
		}
		line = word;
	}
	out.push_back(line);
}
}

int32 DialogTextLength(const std::string& text)
{
	int32 count = 0;
	for (const char c : text)
	{
		count += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
	}
	return count;
}

std::string DialogTextPrefix(const std::string& text, int32 characters)
{
	return text.substr(0, PrefixBytes(text, characters));
}

std::vector<std::string> WrapDialogText(const std::string& text, int32 columns)
{
	std::vector<std::string> lines;
	for (size_t start = 0; start <= text.size();)
	{
		size_t end = text.find('\n', start);
		end = end == std::string::npos ? text.size() : end;
		const size_t length = end > start && text[end - 1] == '\r' ? end - start - 1 : end - start; // Windows ends
		WrapParagraph(text.substr(start, length), columns, lines);
		start = end + 1;
	}
	return lines;
}
