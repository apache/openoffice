#!/bin/sh
# *************************************************************
#
#  Licensed to the Apache Software Foundation (ASF) under one
#  or more contributor license agreements.  See the NOTICE file
#  distributed with this work for additional information
#  regarding copyright ownership.  The ASF licenses this file
#  to you under the Apache License, Version 2.0 (the
#  "License"); you may not use this file except in compliance
#  with the License.  You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
#  Unless required by applicable law or agreed to in writing,
#  software distributed under the License is distributed on an
#  "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
#  KIND, either express or implied.  See the License for the
#  specific language governing permissions and limitations
#  under the License.
#
# *************************************************************

# special handling for mailto: uris
if echo $1 | grep '^mailto:' > /dev/null; then
  if command -v kde-open > /dev/null 2>&1; then
    kde-open "$1" &
  elif command -v xdg-email > /dev/null 2>&1; then
    xdg-email "$1" &
  fi
else
  if command -v kde-open > /dev/null 2>&1; then
    kde-open "$1" &
  elif command -v xdg-open > /dev/null 2>&1; then
    xdg-open "$1" &
  fi
fi

exit 0
