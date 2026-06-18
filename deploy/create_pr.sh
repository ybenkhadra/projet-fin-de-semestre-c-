#!/bin/sh
# Create a PR from current branch to main using gh if available, otherwise print instructions
BRANCH=$(git rev-parse --abbrev-ref HEAD)
if command -v gh >/dev/null 2>&1; then
  gh pr create --fill --base main --head "$BRANCH"
else
  echo "gh CLI not found. Run these commands manually:"
  echo "git push -u origin $BRANCH"
  echo "# Then open a PR in GitHub UI or run: gh pr create --fill --base main --head $BRANCH"
fi
