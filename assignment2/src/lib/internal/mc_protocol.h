#pragma once

// Protocol definitions

#define MC_BUFFER_SIZE 1024
#define MC_TYPE_SIZE 4
#define MC_CHANNEL_NAME_SIZE 32
#define MC_USERNAME_SIZE 32
#define MC_MESSAGE_SIZE 64
#define MC_NUM_CHANNELS_SIZE 4
#define MC_NUM_USERS_SIZE 4
#define MC_DEFAULT_CHANNEL "Common"

// Request and Response Types

enum MchatRequestType
{
    MC_REQ_LOGIN = 0,
    MC_REQ_LOGOUT,
    MC_REQ_JOIN,
    MC_REQ_LEAVE,
    MC_REQ_SAY,
    MC_REQ_LIST,
    MC_REQ_WHO,
    MC_REQ_KEEP_ALIVE
};

enum MchatResponseType
{
    MC_RESP_SAY = 0,
    MC_RESP_LIST,
    MC_RESP_WHO,
    MC_RESP_ERROR
};
