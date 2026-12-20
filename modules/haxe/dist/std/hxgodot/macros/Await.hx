package hxgodot.macros;

#if macro
import haxe.macro.Context;
import haxe.macro.Expr;

using haxe.macro.ExprTools;

class Await {
	static var counter = 0;

	public static function build():Array<Field> {
		var fields = Context.getBuildFields();
		for (field in fields) {
			switch (field.kind) {
				case FFun(fn):
					if (fn.expr == null) {
						continue;
					}
					final isAsync = hasMeta(field.meta, "async");
					if (!isAsync && !containsAwait(fn.expr)) {
						continue;
					}
					if (awaitInNestedFunction(fn.expr)) {
						Context.error("await cannot be used inside a nested function; move it into the outer function", fn.expr.pos);
					}
					final original = fn.ret;
					fn.expr = transform(fn.expr, isAsync);
					if (isAsync) {
						final valueType = isVoidType(original) ? (macro: Dynamic) : original;
						fn.ret = TPath({pack: ["hxgodot"], name: "Future", params: [TPType(valueType)]});
					}
				default:
			}
		}
		return fields;
	}

	static function isVoidType(ct:ComplexType):Bool {
		if (ct == null) {
			return true;
		}
		return switch (ct) {
			case TPath({name: "Void", pack: []}): true;
			default: false;
		}
	}

	static function hasMeta(meta:Metadata, name:String):Bool {
		if (meta == null) {
			return false;
		}
		for (m in meta) {
			if (m.name == name || m.name == ":" + name) {
				return true;
			}
		}
		return false;
	}

	static function isAwaitMeta(m:MetadataEntry):Bool {
		return m.name == "await" || m.name == ":await";
	}

	static function isAwaitExpr(e:Expr):Bool {
		if (e == null) {
			return false;
		}
		return switch (e.expr) {
			case EMeta(m, _) if (isAwaitMeta(m)): true;
			case ECall({expr: EConst(CIdent("await"))}, _): true;
			default: false;
		};
	}

	static function awaitArg(e:Expr):Expr {
		return switch (e.expr) {
			case EMeta(_, value): value;
			case ECall(_, [value]): value;
			default: e;
		};
	}

	static function containsAwait(e:Expr):Bool {
		if (e == null) {
			return false;
		}
		switch (e.expr) {
			case EFunction(_, _):
				return false;
			case EBlock(statements):
				for (statement in statements) {
					if (containsAwait(statement)) {
						return true;
					}
				}
				return false;
			case EMeta(m, value):
				if (isAwaitMeta(m)) {
					return true;
				}
				return containsAwait(value);
			case ECall(callee, args):
				if (isAwaitExpr(e)) {
					return true;
				}
				if (containsAwait(callee)) {
					return true;
				}
				for (arg in args) {
					if (containsAwait(arg)) {
						return true;
					}
				}
				return false;
			default:
		}
		var found = false;
		e.iter(function(child) {
			if (!found && containsAwait(child)) {
				found = true;
			}
		});
		return found;
	}

	static function awaitInNestedFunction(e:Expr):Bool {
		if (e == null) {
			return false;
		}
		return switch (e.expr) {
			case EFunction(_, fn): containsAwait(fn.expr);
			default:
				var found = false;
				e.iter(function(child) {
					if (!found && awaitInNestedFunction(child)) {
						found = true;
					}
				});
				found;
		};
	}

	static function hasLoopJump(e:Expr):Bool {
		if (e == null) {
			return false;
		}
		return switch (e.expr) {
			case EFunction(_, _):
				false;
			case EBreak, EContinue:
				true;
			default:
				var found = false;
				e.iter(function(child) {
					if (!found && hasLoopJump(child)) {
						found = true;
					}
				});
				found;
		};
	}

	static function fresh(prefix:String):String {
		return "__await_" + prefix + (counter++);
	}

	static function ident(name:String, pos:Position):Expr {
		return {expr: EConst(CIdent(name)), pos: pos};
	}

	static function stmtsOf(e:Expr):Array<Expr> {
		if (e == null) {
			return [];
		}
		return switch (e.expr) {
			case EBlock(statements): statements;
			default: [e];
		};
	}

	static function block(expressions:Array<Expr>):Expr {
		return {expr: EBlock(expressions), pos: Context.currentPos()};
	}

	static function localFunction(name:String, body:Expr):Expr {
		return {expr: EFunction(FNamed(name), {args: [], ret: null, expr: body, params: []}), pos: body.pos};
	}

	static function callLocal(name:String):Expr {
		return {expr: ECall(ident(name, Context.currentPos()), []), pos: Context.currentPos()};
	}

	static function isCreateTimerCall(e:Expr):Bool {
		return switch (e.expr) {
			case ECall({expr: EField(_, "create_timer")}, _): true;
			default: false;
		};
	}

	static function onComplete(future:Expr, valueName:String, body:Expr, ?valueType:ComplexType):Expr {
		if (isCreateTimerCall(future)) {
			Context.warning("awaiting a SceneTreeTimer directly does nothing in GDScript (its `await` on a non-signal is a no-op); await its `timeout` signal instead: `await(timer.timeout)`, or use `Future.afterDelay`.", future.pos);
		}
		final arg:FunctionArg = {name: valueName};
		if (valueType != null) {
			arg.type = valueType;
		}
		final fn:Expr = {
			expr: EFunction(FAnonymous, {args: [arg], ret: null, expr: body, params: []}),
			pos: future.pos
		};
		return macro @:pos(future.pos) hxgodot.Awaitable.on($future, $fn);
	}

	static function lowerFirstAwait(e:Expr, name:String, state:{awaited:Expr, done:Bool}):Expr {
		if (e == null || state.done) {
			return e;
		}
		if (isAwaitExpr(e)) {
			state.awaited = awaitArg(e);
			state.done = true;
			return ident(name, e.pos);
		}
		return e.map(function(child) return lowerFirstAwait(child, name, state));
	}

	static function lowerStatement(statement:Expr, rest:Array<Expr>, isAsync:Bool, continuation:Expr):Expr {
		final name = fresh("temp");
		final state = {awaited: (null : Expr), done: false};
		final lowered = lowerFirstAwait(statement, name, state);
		return onComplete(state.awaited, name, process([lowered].concat(rest), isAsync, continuation));
	}

	static function process(statements:Array<Expr>, isAsync:Bool, continuation:Expr):Expr {
		if (statements.length == 0) {
			return continuation;
		}
		final statement = statements[0];
		final rest = statements.slice(1);

		if (isAwaitExpr(statement)) {
			return onComplete(awaitArg(statement), fresh("value"), process(rest, isAsync, continuation));
		}

		switch (statement.expr) {
			case EVars(vars) if (vars.length == 1 && vars[0].expr != null && isAwaitExpr(vars[0].expr)):
				final variable = vars[0];
				return onComplete(awaitArg(variable.expr), variable.name, process(rest, isAsync, continuation), variable.type);
			case EBlock(inner):
				return process(inner.concat(rest), isAsync, continuation);
			case EIf(condition, thenExpr, elseExpr):
				if (containsAwait(condition)) {
					return lowerStatement(statement, rest, isAsync, continuation);
				}
				if (!containsAwait(thenExpr) && !containsAwait(elseExpr)) {
					return block([statement, process(rest, isAsync, continuation)]);
				}
				final after = process(rest, isAsync, continuation);
				final thenBody = process(stmtsOf(thenExpr), isAsync, after);
				final elseBody = elseExpr == null ? after : process(stmtsOf(elseExpr), isAsync, after);
				return {expr: EIf(condition, thenBody, elseBody), pos: statement.pos};
			case EWhile(condition, body, normal):
				if (containsAwait(condition)) {
					Context.error("await cannot be used in a while condition; move it into the loop body", statement.pos);
				}
				if (!containsAwait(body)) {
					return block([statement, process(rest, isAsync, continuation)]);
				}
				if (!normal) {
					Context.error("await cannot be used in a do/while loop", statement.pos);
				}
				if (hasLoopJump(body)) {
					Context.error("break/continue cannot be used in a loop that awaits; restructure the loop", statement.pos);
				}
				final loopName = fresh("loop");
				final after = process(rest, isAsync, continuation);
				final loopCall = callLocal(loopName);
				final inner = process(stmtsOf(body), isAsync, loopCall);
				final loopBody = {expr: EIf(condition, inner, after), pos: body.pos};
				return block([localFunction(loopName, loopBody), loopCall]);
			case EFor(iterator, body):
				if (containsAwait(iterator)) {
					Context.error("await cannot be used in a for-loop header", statement.pos);
				}
				if (!containsAwait(body)) {
					return block([statement, process(rest, isAsync, continuation)]);
				}
				if (hasLoopJump(body)) {
					Context.error("break/continue cannot be used in a loop that awaits; restructure the loop", statement.pos);
				}
				switch (iterator.expr) {
					case EBinop(OpIn, lhs, source):
						final loopVariable = switch (lhs.expr) {
							case EConst(CIdent(name)): name;
							default:
								Context.error("await in a for loop requires a simple loop variable", lhs.pos);
						};
						final iterName = fresh("iter");
						final loopName = fresh("loop");
						final after = process(rest, isAsync, continuation);
						final loopCall = callLocal(loopName);
						final inner = process(stmtsOf(body), isAsync, loopCall);
						final iterType:ComplexType = macro: hxgodot.async.LoopIterator<Dynamic>;
						final iterDecl:Expr = {
							expr: EVars([{
								name: iterName,
								type: iterType,
								expr: macro ($source : hxgodot.async.LoopIterator<Dynamic>)
							}]),
							pos: iterator.pos
						};
						final iteratorField = {expr: EField(ident(iterName, iterator.pos), "hasNext"), pos: iterator.pos};
						final hasNext = {expr: ECall(iteratorField, []), pos: iterator.pos};
						final nextField = {expr: EField(ident(iterName, iterator.pos), "next"), pos: iterator.pos};
						final nextCall = {expr: ECall(nextField, []), pos: iterator.pos};
						final declareLoopVariable:Expr = {expr: EVars([{name: loopVariable, type: null, expr: nextCall}]), pos: iterator.pos};
						final loopBody:Expr = {expr: EIf(hasNext, block([declareLoopVariable, inner]), after), pos: body.pos};
						return block([iterDecl, localFunction(loopName, loopBody), loopCall]);
					default:
						Context.error("await in a for loop requires an `in` iterator", iterator.pos);
						return macro {};
				}
			case EReturn(value):
				if (value != null && containsAwait(value)) {
					final name = fresh("temp");
					final state = {awaited: (null : Expr), done: false};
					final lowered = lowerFirstAwait(value, name, state);
					final returned:Expr = {expr: EReturn(lowered), pos: statement.pos};
					return onComplete(state.awaited, name, process([returned], isAsync, continuation));
				}
				if (isAsync) {
					final returned = value == null ? macro null : value;
					final complete = {expr: ECall(ident("__return", statement.pos), [returned]), pos: statement.pos};
					final ret = {expr: EReturn(null), pos: statement.pos};
					return block([complete, ret]);
				}
				return statement;
			case ESwitch(_, _, _), ETry(_, _):
				if (containsAwait(statement)) {
					Context.error("await cannot be used inside switch or try/catch; assign the awaited value first", statement.pos);
				}
				return block([statement, process(rest, isAsync, continuation)]);
			default:
				if (containsAwait(statement)) {
					return lowerStatement(statement, rest, isAsync, continuation);
				}
				return block([statement, process(rest, isAsync, continuation)]);
		}
	}

	static function transform(body:Expr, isAsync:Bool):Expr {
		final fallthrough = isAsync ? (macro __return(null)) : (macro {});
		final processed = process(stmtsOf(body), isAsync, fallthrough);
		if (isAsync) {
			final run:Expr = {
				expr: EFunction(FAnonymous, {args: [{name: "__return"}], ret: null, expr: processed, params: []}),
				pos: body.pos
			};
			return macro @:pos(body.pos) return hxgodot.Future.create($run);
		}
		return processed;
	}
}
#end
