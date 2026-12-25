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
  var LIST_ROW = "cnt-info-";
  var MARKER = "cnt-info-installed-in";
  var TITLE_ID = /[A-Z]{4}[0-9]{5}/;

  function say(text) {
    try {
      if (g.console && g.console.log)
        g.console.log("[nexHEN] debug play time " + text);
      else if (typeof g.nativeLoggingHook === "function")
        g.nativeLoggingHook("[nexHEN] debug play time " + text, 1);
    } catch (e) {}
  }

  function titleOf(props) {
    if (!props)
      return null;

    if (typeof props.titleId === "string" && TITLE_ID.test(props.titleId))
      return props.titleId.match(TITLE_ID)[0];

    for (var key in props) {
      var value = props[key];

      if (typeof value === "string" && /^[A-Z]{4}[0-9]{5}$/.test(value))
        return value;
    }

    var icon = props.icon0Path;

    return typeof icon === "string" && TITLE_ID.test(icon)
               ? icon.match(TITLE_ID)[0]
               : null;
  }

  function rowList(node, depth) {
    if (!node || depth > 12)
      return null;

    if (Array.isArray(node)) {
      for (var i = 0; i < node.length; i++) {
        var item = node[i];

        if (item && item.props && item.props.firstLineLabel &&
            typeof item.props.testID === "string" &&
            item.props.testID.indexOf(LIST_ROW) === 0)
          return node;
      }

      for (var j = 0; j < node.length; j++) {
        var found = rowList(node[j], depth + 1);

        if (found)
          return found;
      }

      return null;
    }

    return node.props ? rowList(node.props.children, depth + 1) : null;
  }

  function copy(element, props, key) {
    var out = {};
    var merged = {};

    for (var name in element)
      out[name] = element[name];

    for (var prop in element.props)
      merged[prop] = element.props[prop];

    for (var change in props)
      merged[change] = props[change];

    out.props = merged;

    if (key !== undefined)
      out.key = key;

    return out;
  }

  var DROPPED = {"cnt-info-download-status": true, "cnt-info-app-starting": true};

  function arrangeRows(id, tree) {
    var list = rowList(tree, 0);

    if (!list || !list.length)
      return;

    for (var i = list.length - 1; i >= 0; i--)
      if (list[i] && list[i].props && DROPPED[list[i].props.testID])
        list.splice(i, 1);

    for (var j = 0; j < list.length; j++)
      if (list[j] && list[j].props &&
          list[j].props.testID === "cnt-info-play-time")
        return;

    var first = list[0];

    if (!first || !first.props)
      return;

    var times = g.__nexhenPlayTime || {};
    var text = id && typeof times[id] === "string" ? times[id] : "None yet";
    var label = first.props.firstLineLabel;
    var value = first.props.firstLineValue;

    if (!label || !label.props || !value || !value.props)
      return;

    list.unshift(copy(first, {
      testID: "cnt-info-play-time",
      firstLineLabel: copy(label, {children: "Play time"}),
      firstLineValue: copy(value, {children: text})
    }, "nexhen-play-time"));
  }

  function shown(id, props) {
    var names = g.__nexhenNames || {};
    var versions = g.__nexhenVersions || {};
    var changes = {};
    var changed = false;

    if (!id || !props)
      return null;

    if (typeof names[id] === "string" && names[id] &&
        names[id] !== props.titleName) {
      changes.titleName = names[id];
      changed = true;
    }

    var version = versions[id];

    if (typeof version === "string" && version) {
      version = version.replace(/^0+(?=[0-9])/, "");

      if (version !== props.version) {
        changes.version = version;
        changed = true;
      }
    }

    if (!changed)
      return null;

    var out = {};

    for (var name in props)
      out[name] = props[name];

    for (var change in changes)
      out[change] = changes[change];

    return out;
  }

  function patch(exported) {
    var screen = exported && exported.default;
    var proto = screen && screen.prototype;

    if (!proto || typeof proto.render !== "function" || proto.__nexhenPlayTime)
      return false;

    var render = proto.render;

    proto.render = function () {
      var props = this.props;
      var id = null;
      var tree;

      try {
        id = titleOf(props);
        var replaced = shown(id, props);

        if (replaced)
          this.props = replaced;
      } catch (e) {
        say("props failed: " + e);
      }

      try {
        tree = render.apply(this, arguments);
      } finally {
        this.props = props;
      }

      try {
        arrangeRows(id, tree);
      } catch (e) {
        say("rows failed: " + e);
      }

      return tree;
    };
    proto.__nexhenPlayTime = true;

    return true;
  }

  function wrap(define) {
    var wrapped = function (factory) {
      var source = "";

      try {
        source = typeof factory === "function" ? String(factory) : "";
      } catch (e) {}

      if (source.indexOf(MARKER) >= 0) {
        var original = factory;

        arguments[0] = function (global, require, importDefault, importAll,
                                 module, exports) {
          var result = original.apply(this, arguments);

          say(patch(module && module.exports) ? "information page patched"
                                              : "information page not patched");

          return result;
        };
      }

      return define.apply(this, arguments);
    };

    wrapped.__nexhenPlayTime = true;

    return wrapped;
  }

  var current = g.__d;

  if (typeof current === "function") {
    if (!current.__nexhenPlayTime)
      g.__d = wrap(current);

    return;
  }

  try {
    Object.defineProperty(g, "__d", {
      configurable: true,
      enumerable: true,
      get: function () { return current; },
      set: function (value) {
        current = typeof value === "function" && !value.__nexhenPlayTime
                      ? wrap(value)
                      : value;
      }
    });
  } catch (e) {
    say("no module definer to wrap: " + e);
  }
})(typeof globalThis !== "undefined" ? globalThis : this);
