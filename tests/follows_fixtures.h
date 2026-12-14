#pragma once
// Sample replies shaped like gql.twitch.tv answers to the TwitchMultiview follows query.
// (Names and numbers are made up.)

static const char kFollowsPage1[] = R"JSON({
  "data": {"currentUser": {"id": "1000", "login": "viewerone", "displayName": "ViewerOne",
    "follows": {"totalCount": 5,
      "edges": [
        {"cursor": "c1", "node": {"id": "11", "login": "alpha", "displayName": "Alpha",
           "profileImageURL": "https://static-cdn.jtvnw.net/jtv_user_pictures/alpha-70x70.png",
           "stream": {"id": "9001", "title": "  Speedrun   practice ", "viewersCount": 1234,
                      "previewImageURL": "https://static-cdn.jtvnw.net/previews-ttv/live_user_alpha-320x180.jpg",
                      "game": {"id": "1", "displayName": "Celeste"}}}},
        {"cursor": "c2", "node": {"id": "12", "login": "Bravo", "displayName": "bravo",
           "profileImageURL": "https://static-cdn.jtvnw.net/jtv_user_pictures/bravo-70x70.png", "stream": null}},
        {"cursor": "c3", "node": null}
      ],
      "pageInfo": {"hasNextPage": true}}}},
  "extensions": {"durationMilliseconds": 40, "requestID": "X"}
})JSON";

static const char kFollowsPage2[] = R"JSON({
  "data": {"currentUser": {"id": "1000", "login": "viewerone", "displayName": "ViewerOne",
    "follows": {"totalCount": 5,
      "edges": [
        {"cursor": "c4", "node": {"id": "14", "login": "delta", "displayName": "Delta",
           "profileImageURL": "", "stream": {"id": "9002", "title": "t", "viewersCount": 20500,
                      "previewImageURL": "", "game": null}}},
        {"cursor": "c5", "node": {"id": "11", "login": "alpha", "displayName": "Alpha", "stream": null}},
        {"cursor": "c6", "node": {"id": "16", "login": "echo", "displayName": "Echo", "stream": {"id": "9003",
           "title": "x", "viewersCount": 1234, "game": {"id": "2", "displayName": "Chess"}}}}
      ],
      "pageInfo": {"hasNextPage": false}}}}
})JSON";

static const char kFollowsNotLoggedIn[] = R"JSON({"data":{"currentUser":null},"extensions":{"durationMilliseconds":3,"requestID":"X"}})JSON";
static const char kFollowsUnauthorized[] = R"JSON({"error":"Unauthorized","status":401,"message":"The \"Authorization\" token is invalid."})JSON";
static const char kFollowsIntegrityObj[] = R"JSON({"errors":[{"message":"failed integrity check"}],"data":{"currentUser":null}})JSON";
static const char kFollowsSchema[] = R"JSON({"errors":[{"message":"Cannot query field \"follows\" on type \"User\".","path":["query","currentUser"]}]})JSON";
static const char kFollowsServiceError[] = R"JSON({"errors":[{"message":"service error"}],"data":null})JSON";
