/*
 * Copyright (c) 2010-2017 OTClient <https://github.com/edubart/otclient>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */


#ifndef GRAPHICALAPPLICATION_H
#define GRAPHICALAPPLICATION_H

#include "application.h"
#include <atomic>
#include <framework/graphics/declarations.h>
#include <framework/core/inputevent.h>
#include <framework/core/adaptiverenderer.h>
#include <framework/util/framecounter.h>

class GraphicalApplication : public Application
{
public:
    void init(std::vector<std::string>& args);
    void deinit();
    void terminate();
    void run();
    void poll();
    void pollGraphics();
    void close();

    bool willRepaint() { return m_mustRepaint; }
    void repaint() { m_mustRepaint = true; }

    void setMaxFps(int maxFps) { m_maxFps = maxFps; }
    int getMaxFps() { return m_maxFps; }
    int getFps() { return m_graphicsFrames.getFps(); }
    int getGraphicsFps() { return m_graphicsFrames.getFps(); }
    int getProcessingFps() { return m_processingFrames.getFps(); }

    bool isOnInputEvent() { return m_onInputEvent; }

    int getIteration() {
        return m_iteration;
    }

    void doScreenshot(std::string file);
    // Ethedor (15/11/2026): print num caminho do Windows (UTF-8, ex.: C:\Users\X\Pictures\a.png) - o doScreenshot so
    // escreve dentro da pasta de dados do jogo (PhysFS). pastaGravavel = a pasta existe e deixa criar arquivo.
    void doScreenshotTo(std::string path);
    bool pastaGravavel(std::string dir);
    void scaleUp();
    void scaleDown();
    void scale(float value);
    void setSmooth(bool value);

    void doMapScreenshot(std::string fileName);

    // Ethedor (05/11/2026): gravador de video (.avi MJPEG) - botao "Gravar" da barra de cima
    bool startRecording(std::string file, int fps);
    std::string stopRecording();
    bool isRecording();
    // 0 = padrao (ate 1920 px / qualidade 75 = ~0,1 bit por pixel no MP4). Vale para a proxima gravacao.
    void setRecordingQuality(int maxWidth, int quality);
    // Ethedor (20/11/2026): live no YouTube/Twitch (ethedor_live.h). startLive devolve "" ou o texto do erro;
    // liveStatus = "estado\tsegundos\tkbps\tatrasoMs\tmensagem"; liveLog = ultimas linhas do ffmpeg (sem a chave)
    std::string startLive(std::string servico, std::string chave, int qualidade, bool comSom);
    void stopLive();
    std::string liveStatus();
    std::string liveLog();
    // Ethedor (10/12/2026): "Jogando Ethedor Online" no Discord (ethedor_discord.h)
    void discordSet(std::string clientId, std::string atividadeJson);
    std::string discordStatus();

protected:
    void resize(const Size& size);
    void inputEvent(InputEvent event);

private:
    int m_iteration = 0;
    std::atomic<float> m_scaling = 1.0;
    std::atomic<float> m_lastScaling = 1.0;
    std::atomic_int m_maxFps = 100;
    stdext::boolean<false> m_onInputEvent;
    stdext::boolean<false> m_mustRepaint;
    FrameBufferPtr m_framebuffer, m_mapFramebuffer;
    FrameCounter m_graphicsFrames;
    FrameCounter m_processingFrames;
    stdext::timer m_windowPollTimer;
    void captureRecordingFrame();
    std::mutex m_recordMutex;
    std::shared_ptr<class EthedorVideoRecorder> m_recorder;
    std::atomic_bool m_recording{ false };
    std::atomic_bool m_live{ false };
    ticks_t m_recordLast = 0;
    int m_recordMaxWidth = 0, m_recordQuality = 0;
};

extern GraphicalApplication g_app;

#endif
