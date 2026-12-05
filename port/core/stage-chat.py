#!/usr/bin/env python3
"""Extract the upstream chat wire formats, independent of CAsyncSocket."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
output = Path(sys.argv[1])
source = (root / 'chatsock.cpp').read_text()
header = (root / 'chatsock.h').read_text()

def between(text, first, last):
    start = text.index(first)
    return text[start:text.index(last, start)]

constants = between(header, '#define CHAT_NAME_CHANGE', '// types of ChatNotes')
constants = re.sub(r'^#define (CHAT_\w+)\s+([^\n/]+).*$',
                   r'inline constexpr int \1 = \2;', constants, flags=re.M)
decoder = between(source, '    switch (m_iChatConnectionType)\n      {',
                  '    }   // end of extracting messages')
decoder = decoder.replace('return;', 'return {};')
decoder = decoder.replace(
    'ProcessChatMessage ((unsigned char) strChatMessage [0], strChatMessage.Mid (1));',
    'if (strChatMessage.IsEmpty()) throw std::invalid_argument("Empty MudMaster chat frame");\n'
    '          return Frame{(unsigned char) strChatMessage[0], strChatMessage.Mid(1)};')
decoder = decoder.replace('ProcessChatMessage (CHAT_FILE_BLOCK, strBuffer);',
                          'return Frame{CHAT_FILE_BLOCK, strBuffer};')
decoder = decoder.replace('ProcessChatMessage (iCommand, strChatMessage);',
                          'return Frame{static_cast<unsigned>(iCommand), strChatMessage};')
encoder = between(source, '  CString strData;\n\n  switch (m_iChatConnectionType)',
                  '  SendData (strData);')
stamps = source[source.index('long CChatSocket::GetStamp ('):]
stamps = stamps.replace('long CChatSocket::GetStamp (', 'std::uint32_t GetStamp (')
stamps = stamps.replace('long iStamp = (int)', 'std::uint32_t iStamp = (std::uint32_t)')
stamps = stamps.replace('(((int)', '(((std::uint32_t)')
stamps = stamps.replace('CString CChatSocket::MakeStamp (const long iStamp)',
                        'CString MakeStamp (const std::uint32_t iStamp)')
output.mkdir(parents=True, exist_ok=True)
note_types = between(header, '// types of ChatNotes', '// this is for making an outgoing call')
(output / 'chat_constants.inc').write_text(constants + note_types)
(output / 'chat_decode.inc').write_text(decoder)
(output / 'chat_encode.inc').write_text(encoder)
(output / 'chat_stamps.inc').write_text(stamps)
