// StreamResponse.h
#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <new>
#include <esp_heap_caps.h>

#include "sys_log.h"

// The stream's cbuf throws std::bad_alloc when the heap runs out, which aborts the async_tcp task.
// Build the response with fill(response) and answer 503 instead.
// Pass the content length as bufferSize when known: the stream grows by the missing bytes on every
// write that does not fit (allocate, copy, free), which for JSON means once per character.
template <typename Fill>
void sendStreamResponse(AsyncWebServerRequest *request, const char *contentType, Fill fill, size_t bufferSize = RESPONSE_STREAM_BUFFER_SIZE)
{
  AsyncResponseStream *response = nullptr;
  try
  {
    response = request->beginResponseStream(contentType, bufferSize);
    fill(response);
  }
  catch (const std::bad_alloc &)
  {
    delete response;
    // every refused request would otherwise write a flash log line: one per 10 min
    static uint32_t lastLogged = 0;
    const uint32_t now = millis();
    if (lastLogged == 0 || now - lastLogged > 10UL * 60 * 1000)
    {
      lastLogged = now;
      E_LOG("NET: heap exhausted, returning 503 (free:%u block:%u)", heap_caps_get_free_size(MALLOC_CAP_8BIT), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
    request->send(503, "text/plain", "Service unavailable (low memory)");
    return;
  }
  request->send(response);
}
