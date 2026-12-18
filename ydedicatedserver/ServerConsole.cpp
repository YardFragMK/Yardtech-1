/*
Copyright (c) 2026 Melih Karabıyık

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "ServerConsole.h"
#include <thread>
#include <mutex>
#include <deque>
#include <iostream>
#include <atomic>

namespace {
    std::thread s_thread;
    std::mutex s_mutex;
    std::deque<std::string> s_commandQueue;
    std::atomic<bool> s_running{ false };

    void ReadLoop() {
        std::string line;
        while (s_running && std::getline(std::cin, line)) {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_commandQueue.push_back(line);
        }
    }
}

void ServerConsole::Start() {
    s_running = true;
    s_thread = std::thread(ReadLoop);
}

void ServerConsole::Stop() {
    s_running = false;
    // std::cin okumasi bloklu oldugu icin thread'i "zorla" durdurmuyoruz;
    // program kapanirken isletim sistemi kaynagi geri alir. detach ile
    // ana thread'in cikisini beklemesine gerek birakmiyoruz.
    if (s_thread.joinable()) {
        s_thread.detach();
    }
}

bool ServerConsole::PopCommand(std::string& outLine) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_commandQueue.empty()) return false;
    outLine = s_commandQueue.front();
    s_commandQueue.pop_front();
    return true;
}