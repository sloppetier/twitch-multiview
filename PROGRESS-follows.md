# PROGRESS — followed channels (v1.3.0)

- [x] 1. GQL client core (TwitchFollows): query, parsing, pagination, errors, sorting + selftests
- [x] 2. Followed dock panel (UI), MainWindow integration, settings (refresh interval), RU translation
- [ ] 3. GUI tests (no token / fake token), live anonymous query-shape validation, Wine run
- [ ] 4. Docs + screenshots
- [ ] 5. Release v1.3.0

## Notes
- Query shape validated anonymously against gql.twitch.tv (validation errors are returned even without a token; valid queries give `currentUser: null`).
- Fields: currentUser{id login displayName follows(first:100, after:$cursor){totalCount edges{cursor node{id login displayName profileImageURL(width:70) stream{id title viewersCount previewImageURL(width:320,height:180) game{id displayName}}}} pageInfo{hasNextPage}}}
- Fallback: currentUser.followedLiveUsers (live only) if `follows` stops validating.
