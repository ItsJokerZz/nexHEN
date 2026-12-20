/*
Copyright (C) 2026 ItsJokerZz

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 3, or (at your option) any
later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; see the file COPYING. If not, see
<http://www.gnu.org/licenses/>.
*/

(function (g) {
  var NX = g.__nexhen;

  if (!NX || NX.titleNames)
    return;

  NX.titleNames = function () {
    var saved = g.__nexhenNames;
    var out = {};
    var count = 0;

    if (saved && typeof saved === "object")
      for (var id in saved)
        if (NX.has(saved, id) && typeof saved[id] === "string" && saved[id]) {
          out[id] = saved[id];
          count++;
        }

    return count ? out : null;
  };

  var TITLE_ID = /^[A-Z]{4}[0-9]{5}$/;
  var TITLE_KEY = /^TITLE(_[0-9]{2})?$/;

  function renameRow(row, names, inherited) {
    var own = row.titleId || row.primaryTitleId;
    var id = typeof own === "string" && TITLE_ID.test(own) ? own : inherited;

    if (!id || !NX.has(names, id))
      return id;

    var name = names[id];

    if (typeof row.titleName === "string")
      row.titleName = name;

    if (!own || row.primaryTitleId === id) {
      if (typeof row.conceptName === "string")
        row.conceptName = name;

      if (typeof row.primaryTitleName === "string")
        row.primaryTitleName = name;
    }

    if (typeof row.key === "string" && TITLE_KEY.test(row.key)) {
      if (typeof row.data === "string")
        row.data = name;

      if (typeof row.val === "string")
        row.val = name;
    }

    for (var key in row)
      if (NX.has(row, key) && TITLE_KEY.test(key) && typeof row[key] === "string")
        row[key] = name;

    var localized = row.localizedTitleName;

    if (localized && localized.metadata && typeof localized.metadata === "object")
      for (var language in localized.metadata)
        if (NX.has(localized.metadata, language) &&
            typeof localized.metadata[language] === "string")
          localized.metadata[language] = name;

    return id;
  }

  function renameResult(value, names, depth, inherited) {
    if (!value || typeof value !== "object" || depth > 5)
      return value;

    if (Array.isArray(value)) {
      for (var i = 0; i < value.length; i++)
        renameResult(value[i], names, depth + 1, inherited);

      return value;
    }

    var id = renameRow(value, names, inherited);

    for (var key in value)
      if (NX.has(value, key) && value[key] && typeof value[key] === "object")
        renameResult(value[key], names, depth + 1, id);

    return value;
  }

  function wrapRead(database, method) {
    var original = database[method];

    if (typeof original !== "function" || original.__nexhenNames)
      return false;

    var wrapped = function () {
      var result = original.apply(this, arguments);
      var asked = typeof arguments[1] === "string" && TITLE_ID.test(arguments[1])
                      ? arguments[1]
                      : null;
      var names = NX.titleNames();

      if (!names || !result || typeof result.then !== "function")
        return result;

      return result.then(function (value) {
        try {
          return renameResult(value, NX.titleNames() || names, 0, asked);
        } catch (e) {
          NX.log("names", method + " rename failed: " + e);
          return value;
        }
      });
    };

    wrapped.__nexhenNames = true;
    database[method] = wrapped;

    return true;
  }

  NX.watch("Database", function (exported, id) {
    var database = exported.Database;

    if (!database || typeof database.getItems2 !== "function" ||
        typeof database.createAdapter !== "function")
      return;

    var count = 0;

    count += wrapRead(database, "getItems");
    count += wrapRead(database, "getItems2");
    count += wrapRead(database, "getItemById");
    NX.trace("names", "title names hooked " + count + " database read(s) in module " + id);
  });
})(typeof globalThis !== "undefined" ? globalThis : this);
