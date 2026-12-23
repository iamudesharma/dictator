// This worker receives JSON from a local file. Prompts and audio never appear in argv.
#include "engine.h"
#include <fstream>
#include <cstdio>
#include <string>
int main(int argc, char **argv) {
    if (argc != 5) return 64;
    const bool audio = std::string(argv[1]) == "audio";
    std::ifstream input(argv[3]);
    std::string message((std::istreambuf_iterator<char>(input)), {});
    if (message.empty()) return 65;
    auto settings = litert_lm_engine_settings_create(argv[2], audio ? "gpu" : "cpu", nullptr, audio ? "cpu" : nullptr);
    if (!settings) return 66;
    litert_lm_engine_settings_set_cache_dir(settings, argv[4]);
    litert_lm_engine_settings_set_max_num_tokens(settings, 4096);
    auto engine = litert_lm_engine_create(settings);
    litert_lm_engine_settings_delete(settings);
    if (!engine) return 67;
    auto session = litert_lm_session_config_create();
    if (!session) return 68;
    auto config = litert_lm_conversation_config_create(engine,session,nullptr,nullptr,nullptr,false);
    litert_lm_session_config_delete(session);
    if (!config) return 69;
    auto chat = litert_lm_conversation_create(engine,config);
    litert_lm_conversation_config_delete(config);
    if (!chat) return 70;
    auto result = litert_lm_conversation_send_message(chat,message.c_str(),nullptr,nullptr);
    if (!result) return 71;
    auto json = litert_lm_json_response_get_string(result);
    if (!json) return 72;
    std::puts(json);
    litert_lm_json_response_delete(result);
    litert_lm_conversation_delete(chat);
    litert_lm_engine_delete(engine);
}
